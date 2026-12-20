# vibra-mini IPC API Specification

**Status:** Implemented in `vibra-mini`; pending Raspberry Pi / Linux target verification
**Applies to:** `lo-tech-systems/vibra-mini` fork and `autostream_core.py` `VibraClient`

---

## 1. Overview

The Vibra fork runs as a long-lived daemon process (`vibra-mini`) alongside the
existing `autostream_monitor` daemon. Python communicates with it over a Unix domain
socket using the same framing convention already established for the monitor: one
newline-terminated UTF-8 JSON line per message, with an optional raw binary payload
immediately following a request line when transferring PCM audio.

All recognition work -- fingerprint generation and the HTTP round-trip to
Shazam's servers -- executes inside the daemon. Python's role is to transfer PCM,
receive a normalized JSON result, and translate it into a `TrackIdentificationResult`.

---

## 2. Daemon Lifecycle

### 2.1 Binary location

```
/opt/autostream/vibra/bin/vibra-mini
```

Installed by this repo's standalone `scripts/install-vibra-mini.sh`, or by a
future Autostream installer hand-off that calls or vendors that flow.

### 2.2 Socket path

```
/tmp/vibra-mini.sock
```

The daemon creates and owns this socket. Python connects to it. The path is a
compile-time default; it can be overridden via a command-line argument for testing.
On startup, the daemon unlinks any stale socket file at the configured path before
binding. On graceful shutdown, it unlinks the socket file where possible.

### 2.3 Start and supervision

The daemon is started and supervised by systemd, using the same deployment model as
`autostream_monitor`.

The service unit is `vibra-mini.service`:

- `User=autostream`, `Group=autostream`
- `ExecStart=/opt/autostream/vibra/bin/vibra-mini --socket /tmp/vibra-mini.sock`
- `Restart=on-failure`, `RestartSec=5`
- stdout/stderr are appended to `/var/log/autostream/vibra-mini.log`

`autostream.service` should use `Wants=vibra-mini.service` and
`After=vibra-mini.service`, not `Requires=...`. Track identification is an
optional feature; the coordinator must still start if the Vibra binary or service is
temporarily unavailable.

### 2.4 Connection model

- One Unix domain socket, `SOCK_STREAM`.
- One client at a time (the Python coordinator's `VibraClient`). No concurrent
  clients are supported or needed.
- The daemon enters a simple accept loop: accept one connection, process requests
  serially until the client disconnects, then accept the next connection.
- Python connects lazily: no socket is opened while track identification is disabled,
  while no input is capturing, or while no recognition attempt is due.
- If two autostream inputs trigger identification at nearly the same time, their
  requests are serialized. The production provider should share one process-wide
  `VibraClient`, whose internal lock serializes concurrent worker calls before they
  reach the socket. If separate clients are ever used in tests, the daemon still
  handles them one at a time; the second client waits until the first request
  completes or times out.
- `VibraClient` may keep a connection open for the duration of an active playback
  session, but it must close it when track identification is disabled or playback
  stops. It may also close after each `recognize` call. The daemon may reuse
  libcurl connections internally, so Python socket persistence is not required for
  HTTP reuse.
- On EOF, timeout, or socket error during `recognize`, `VibraClient` closes the
  socket, reconnects, and retries the same request once. If the retry fails, the
  exception propagates to the track-identification worker and is surfaced as
  `state="error"`.
- If the socket path does not exist because `vibra-mini.service` never
  started, the binary was not built, or the daemon has not yet created the socket,
  `connect()` raises `FileNotFoundError` (an `OSError`). `VibraClient` applies the
  same retry-once rule, then lets the exception propagate so the coordinator reports
  `state="error"` without affecting playback.

### 2.5 Idle client timeout

The daemon disconnects a client that sends no request within **30 seconds**. This
prevents a dead Python process from holding the socket indefinitely. The timeout is
long enough to cover the maximum Shazam HTTP round-trip plus generous headroom.
Python must not rely on idle socket persistence. It connects lazily and retries the
same `recognize` request once after EOF, timeout, or socket error, so an idle
disconnect between attempts must not cause a missed recognition.

---
## 3. Protocol Framing

### 3.1 Request

A request consists of:

1. One UTF-8 JSON object followed immediately by a newline (`\n`).
2. For `recognize` requests only: a raw binary PCM payload whose length is declared
   in the JSON (see Â§4.1). No separator between the JSON line and the binary payload.

### 3.2 Response

A response is always:

1. One UTF-8 JSON object followed immediately by a newline (`\n`).
2. No binary payload on any response type.

### 3.3 Error convention

All responses include `"ok": true` or `"ok": false`. When `"ok"` is `false`, a
`"error"` string field is present describing the failure category.

Python treats:

- `{"ok":true,"matched":false}` as a successful lookup with no catalog match, mapped
  to `state="not_found"`.
- `{"ok":false,...}` as an operational recognition error. `VibraShazamProvider`
  raises a typed exception carrying the daemon error string; the service layer logs
  the sanitized error and re-raises; the coordinator worker maps it to
  `state="error"`.

This distinction is important: "Shazam could not identify the clip" and "the
recognizer failed" must not collapse into the same UI state.

### 3.4 Maximum message sizes

| Direction | Maximum size |
|---|---|
| Request JSON line | 256 bytes |
| Binary PCM payload | `rate x max_seconds x 2` = 16000 x 20 x 2 = **640,000 bytes** |
| Response JSON line | 4,096 bytes (accommodates full artwork URL and title/artist) |

The daemon rejects requests whose declared `frames` field would exceed the maximum
payload and responds with `"ok": false, "error": "payload_too_large"`.

If the request JSON line exceeds the maximum length before a newline is received,
is not valid UTF-8, is not valid JSON, or is not a JSON object, the daemon responds
with `"ok": false, "error": "bad_request"` when it can still write a response. It
then closes the client connection to avoid interpreting any remaining bytes as a
new request.

---

## 4. Commands

### 4.1 `recognize`

Perform a Shazam recognition on a PCM audio clip.

**Request JSON:**

```json
{"type":"recognize","frames":320000,"rate":16000,"channels":1,"bits":16}
```

| Field | Type | Description |
|---|---|---|
| `type` | string | Always `"recognize"` |
| `frames` | integer | Number of mono PCM samples in the following binary payload |
| `rate` | integer | Sample rate in Hz. Must be `16000` in this version |
| `channels` | integer | Channel count. Must be `1` (mono) |
| `bits` | integer | Bit depth. Must be `16` |

Immediately following the JSON line (no separator): `frames x 2` bytes of raw signed
16-bit little-endian mono PCM at 16000 Hz.

The daemon rejects requests with fewer than `16000 x 5 = 80,000` frames (5 seconds)
and responds with `"ok": false, "error": "too_short"` without performing
fingerprinting or network I/O.

If the client disconnects, times out, or sends fewer than `frames x 2` payload bytes,
the daemon closes the connection without sending a response. From Python's
perspective this is an EOF/socket failure, so `VibraClient` applies its normal
reconnect-and-retry-once behavior.

**Success response â€” matched:**

```json
{"ok":true,"matched":true,"title":"Song Title","artist":"Artist Name","artwork_url":"https://is2-ssl.mzstatic.com/.../400x400cc.jpg"}
```

| Field | Type | Description |
|---|---|---|
| `ok` | bool | `true` |
| `matched` | bool | `true` â€” track found in Shazam catalog |
| `title` | string | Track title as returned by Shazam |
| `artist` | string | Artist name (`subtitle` in raw Shazam JSON) |
| `artwork_url` | string | Shazam/Apple Music cover art URL, or empty string if absent |
| `track_id` | string | Shazam catalog track key; omitted when absent |
| `album` | string | Album name from the track metadata; omitted when absent |
| `offset_s` | number | Seconds into the track where the match falls; omitted when absent |

**Success response â€” no match:**

```json
{"ok":true,"matched":false}
```

The daemon returns this when Shazam responded successfully but did not recognize the
audio. The Python provider maps this to `matched=False`.

**Error response:**

```json
{"ok":false,"error":"network_timeout"}
```

| `error` value | Meaning |
|---|---|
| `too_short` | Payload declared fewer than 5 s of audio |
| `payload_too_large` | Payload declared more than 20 s of audio |
| `bad_request` | Request JSON is malformed, missing required fields, or uses the wrong type/rate/channels/bits |
| `fingerprint_failed` | Fingerprint generation failed internally |
| `network_timeout` | Shazam HTTP request timed out (> 8 s) |
| `network_error` | Shazam HTTP request failed (non-timeout) |
| `http_error` | Shazam returned an unexpected HTTP status code |
| `parse_error` | Shazam response JSON could not be parsed |
| `rate_limited` | Shazam returned HTTP 429 |
| `internal_error` | Unclassified internal failure |

**Error response with upstream HTTP status:**

```json
{"ok":false,"error":"http_error","http_status":403}
```

For the `http_error` and `rate_limited` error values, the response also includes an
`http_status` field: an integer containing the HTTP status code that Shazam's servers
returned (for example `403`, `406`, or `429`). The field is omitted entirely for error
values that do not originate from an upstream HTTP response (`too_short`, `bad_request`,
`fingerprint_failed`, `network_timeout`, `network_error`, `parse_error`,
`internal_error`). This replaced an earlier convention where the status code was
embedded directly in the `error` string as `http_error_<code>`; `error` is now always
the plain string `http_error`, with the code available separately in `http_status`.

### 4.2 `ping`

Health check. Used by `VibraClient` immediately after connecting to confirm the
daemon is alive and responsive before the first recognition attempt.

**Request JSON:**

```json
{"type":"ping"}
```

**Response:**

```json
{"ok":true,"type":"pong","version":"1.0.1"}
```

The `version` field is the semantic version string of the `lo-tech-systems/vibra-mini`
fork, compiled in at build time.

---

## 5. Timing and Rate Limiting

### 5.1 Shazam HTTP timeout

The daemon applies an 8-second timeout to the Shazam HTTP request (libcurl
`CURLOPT_TIMEOUT`). If the request exceeds this, the daemon returns
`"error": "network_timeout"`. The Python coordinator's per-command timeout
(see Â§5.3) must be longer than this.

### 5.2 HTTP connection reuse

The daemon may initialize libcurl once at startup and keep connection reuse enabled.
When libcurl can reuse the underlying TCP connection to Shazam's servers across
consecutive `recognize` requests, subsequent calls may avoid some per-request
latency compared to a subprocess-per-request approach. The IPC protocol does not
require socket persistence on the Python side for this optimization.

### 5.3 Python-side command timeout

`VibraClient` applies a **15-second** wall-clock timeout covering the entire
`recognize` exchange (JSON send + binary send + response read). This covers the
8-second Shazam HTTP timeout plus fingerprint computation time plus network
round-trip variance. If the timeout fires, `VibraClient` closes the connection;
the daemon detects the EOF and waits for the next client.

### 5.4 Rate limiting

The daemon does not implement Shazam rate limiting internally. Autostream's
recognition polling interval (10â€“45 s, configurable) ensures the request rate stays
well below the community-documented limit of approximately 20 requests/minute.
If Shazam returns HTTP 429, the daemon responds with `"error": "rate_limited"` and
`VibraShazamProvider` raises `VibraRateLimitedError`. The coordinator maps the
attempt to `state="error"` and advances `_ti_next_attempt` beyond the normal polling
interval before another recognition attempt is scheduled.

---

## 6. Security and Privacy

- The socket file is created with mode `0600`, owned by the `autostream` user.
  Only the autostream service can connect to it.
- No audio data is persisted to disk by the daemon. The PCM payload is processed
  in memory and discarded after each request.
- Shazam fingerprints are computed from spectral peaks only; the raw PCM is not
  sent to Shazam's servers. The network payload is a compact binary fingerprint.
- The daemon does not log PCM data or full fingerprint bytes.
- No API key is required or handled by the daemon. The unofficial Shazam endpoint
  used by the fork does not require authentication credentials.

---

## 7. Python Client Interface (`VibraClient`)

The `VibraClient` class in `autostream_core.py` (or a dedicated `track_id/vibra_client.py`)
mirrors `MonitorClient` in structure:

```python
class VibraClient:
    DEFAULT_SOCKET_PATH = "/tmp/vibra-mini.sock"
    COMMAND_TIMEOUT     = 15.0   # seconds

    def recognize(self, pcm16_mono: bytes, rate: int = 16000) -> dict:
        """Send PCM to the daemon and return the parsed JSON response dict.

        Returns the response dict on protocol success (check 'ok' and 'matched').
        Reconnects and retries once on EOF/socket/timeout failure, then raises
        OSError on repeated connection/timeout failure.
        """
        ...
```

The `VibraProvider` (see Document Three) owns or receives an injectable
`VibraClient` instance and translates matched/no-match response dicts into a
`TrackIdentificationResult`. It raises typed exceptions for `"ok": false` daemon
responses.

---

## 8. Version Compatibility

The `"version"` field in `pong` responses is diagnostic in this protocol version.
`VibraClient` may log it when connecting so support logs can confirm which daemon
binary is running after an install or update.

No minimum-version enforcement is required for v1. If a future protocol change
needs compatibility checks, enforcement belongs at the Autostream/Python end. The
coordinator may then compare the daemon's reported version or protocol version with
its own minimum supported version and mark track identification unavailable if the
daemon is too old. The coordinator still does not directly supervise or restart
`vibra-mini.service`.

---

## 9. Testing Interface

For unit and integration tests, `VibraClient` accepts an injectable socket path
argument. Tests can start a minimal Python-based fake daemon on a temporary socket
path that returns canned JSON responses, enabling the `VibraProvider` to be tested
without a compiled Vibra binary or network access.


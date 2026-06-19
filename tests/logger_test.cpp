#include <gtest/gtest.h>

#include "daemon/logger.h"

using vibra::GetLogLevel;
using vibra::LogLevel;
using vibra::LogLevelName;
using vibra::SetLogLevel;
using vibra::SetLogLevelFromString;
using vibra::ShouldLog;

TEST(LoggerTest, ParsesKnownLogLevels) {
  EXPECT_TRUE(SetLogLevelFromString("error"));
  EXPECT_EQ(GetLogLevel(), LogLevel::kError);

  EXPECT_TRUE(SetLogLevelFromString("warn"));
  EXPECT_EQ(GetLogLevel(), LogLevel::kWarn);

  EXPECT_TRUE(SetLogLevelFromString("info"));
  EXPECT_EQ(GetLogLevel(), LogLevel::kInfo);

  EXPECT_TRUE(SetLogLevelFromString("debug"));
  EXPECT_EQ(GetLogLevel(), LogLevel::kDebug);

  EXPECT_TRUE(SetLogLevelFromString("spam"));
  EXPECT_EQ(GetLogLevel(), LogLevel::kSpam);
}

TEST(LoggerTest, RejectsUnknownLogLevelWithoutChangingLevel) {
  SetLogLevel(LogLevel::kInfo);

  EXPECT_TRUE(!SetLogLevelFromString("verbose"));
  EXPECT_EQ(GetLogLevel(), LogLevel::kInfo);
}

TEST(LoggerTest, GatesMessagesBySeverity) {
  SetLogLevel(LogLevel::kWarn);

  EXPECT_TRUE(ShouldLog(LogLevel::kError));
  EXPECT_TRUE(ShouldLog(LogLevel::kWarn));
  EXPECT_TRUE(!ShouldLog(LogLevel::kInfo));
  EXPECT_TRUE(!ShouldLog(LogLevel::kDebug));
  EXPECT_TRUE(!ShouldLog(LogLevel::kSpam));
}

TEST(LoggerTest, FormatsLevelNames) {
  EXPECT_STREQ(LogLevelName(LogLevel::kError), "ERROR");
  EXPECT_STREQ(LogLevelName(LogLevel::kWarn), "WARN");
  EXPECT_STREQ(LogLevelName(LogLevel::kInfo), "INFO");
  EXPECT_STREQ(LogLevelName(LogLevel::kDebug), "DEBUG");
  EXPECT_STREQ(LogLevelName(LogLevel::kSpam), "SPAM");
}

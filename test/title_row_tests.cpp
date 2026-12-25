#include <gtest/gtest.h>

#include "title_row.h"
#include "touch_size.h"

TEST(TouchSizeTests, PixelsPerMm) {
  EXPECT_NEAR(PixelsPerMm(1920, 480), 4.0, 0.001);
  EXPECT_NEAR(PixelsPerMm(2400, 150), 16.0, 0.001);
  // Bogus values from display gives the 96 DPI default
  for (double mm : {0.0, -1.0, 1.0, 10000.0})
    EXPECT_NEAR(PixelsPerMm(1920, mm), 96 / 25.4, 0.001);
  EXPECT_NEAR(PixelsPerMm(0, 480), 96 / 25.4, 0.001);
}

TEST(TouchSizeTests, IconSizeFollowsResolution) {
  EXPECT_EQ(IconSize(kCursorSizeMm, 4, 1.0, 1080), 28);
  EXPECT_EQ(IconSize(kCursorSizeMm, 8, 1.0, 2160), 56);
  EXPECT_EQ(IconSize(kFingerSizeMm, 16, 1.0, 1080), 112);
}

TEST(TouchSizeTests, IconSizeFollowsUserScale) {
  EXPECT_EQ(IconSize(kFingerSizeMm, 10, 1.5, 1080), 105);
  // Never below the minimum
  EXPECT_EQ(IconSize(kFingerSizeMm, 10, 0.5, 1080), 50);
  EXPECT_EQ(IconSize(kFingerSizeMm, 10, 0, 1080), 70);
}

TEST(TouchSizeTests, IconSizeLimitedByDisplay) {
  EXPECT_EQ(IconSize(kFingerSizeMm, 16, 2.0, 1080), 180);
}

TEST(FitInDisplayTests, KeepsWindowOnDisplay) {
  const wxSize display(1000, 600);
  EXPECT_EQ(FitInDisplay(wxRect(10, 20, 300, 200), display),
            wxRect(10, 20, 300, 200));
  EXPECT_EQ(FitInDisplay(wxRect(-50, -10, 300, 200), display),
            wxRect(0, 0, 300, 200));
  EXPECT_EQ(FitInDisplay(wxRect(900, 500, 300, 200), display),
            wxRect(700, 400, 300, 200));
  // Rotated from landscape to portrait
  EXPECT_EQ(FitInDisplay(wxRect(500, 100, 900, 400), wxSize(600, 1000)),
            wxRect(0, 100, 600, 400));
}

TEST(SliderValueTests, CoversCompleteRange) {
  // Width 220 and knob 20: the center of the knob goes from 10 to 210.
  EXPECT_EQ(SliderValue(10, 220, 20, 1, 1000), 1);
  EXPECT_EQ(SliderValue(110, 220, 20, 0, 1000), 500);
  EXPECT_EQ(SliderValue(210, 220, 20, 1, 1000), 1000);
  // Outside the slider
  EXPECT_EQ(SliderValue(-50, 220, 20, 1, 1000), 1);
  EXPECT_EQ(SliderValue(500, 220, 20, 1, 1000), 1000);
  // Too small
  EXPECT_EQ(SliderValue(5, 10, 20, 1, 1000), 1);
}

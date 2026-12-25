/***************************************************************************
 *   Copyright (C) 2026 Rick Gleason                                       *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 **************************************************************************/

/**
 * \file
 * Size of icons and other things which are operated by a finger or a cursor.
 * Pure computations without dependencies to the OpenCPN API.
 */

#ifndef VDR_TOUCH_SIZE_H_
#define VDR_TOUCH_SIZE_H_

#include <algorithm>

constexpr double kCursorSizeMm = 7.0;  //!< Icon size when using a mouse
constexpr double kFingerSizeMm = 9.0;  //!< Icon size on touch screens
constexpr double kMinSizeMm = 7.0;     //!< Never smaller, whatever GUI scale

/**
 * Compute display resolution.
 * @param pixels Display size in pixels
 * @param size_mm Size in mm along the same side, as reported by OpenCPN.
 * @return Pixels per mm. If size_mm is obviously wrong, a value
 *   corresponding to a standard 96 DPI display.
 */
inline double PixelsPerMm(int pixels, double size_mm) {
  constexpr double kDefault = 96.0 / 25.4;
  if (pixels <= 0 || !(size_mm > 0)) return kDefault;
  const double result = pixels / size_mm;
  return result < 2.0 || result > 40.0 ? kDefault : result;
}

/**
 * Compute side of a square icon.
 * @param size_mm Wanted size when user has not changed the OpenCPN GUI scale.
 * @param pixels_per_mm Display resolution, see PixelsPerMm()
 * @param user_scale OpenCPN GUI scale set by user, 1.0 is default.
 * @param short_side Shortest side of display in pixels. The result is limited
 *   to a part of this so that a row of icons always fits.
 * @return size in pixels.
 */
inline int IconSize(double size_mm, double pixels_per_mm, double user_scale,
                    int short_side) {
  if (!(user_scale > 0)) user_scale = 1.0;
  const double mm = std::max(size_mm * user_scale, kMinSizeMm);
  const double limit = std::max(short_side / 6.0, 16.0);
  return static_cast<int>(std::min(mm * pixels_per_mm, limit) + 0.5);
}

#endif  // VDR_TOUCH_SIZE_H_

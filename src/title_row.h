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
 * Window decorations for platforms which do not have any.
 *
 * Android does not draw window frames, so there is nothing to drag, no close
 * button and no border to resize. TitleRow and ResizeGrip replaces these.
 */

#ifndef VDR_TITLE_ROW_H_
#define VDR_TITLE_ROW_H_

#include <functional>

#include <wx/wxprec.h>
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include <wx/aui/aui.h>
#include <wx/dialog.h>
#include <wx/panel.h>
#include <wx/slider.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>

/** True if windows needs to draw their own title row and resize grip. */
#if defined(__ANDROID__) || defined(VDR_OWN_TITLE_ROW)
constexpr bool kOwnTitleRow = true;
#else
constexpr bool kOwnTitleRow = false;
#endif

/**
 * Side in pixels of an icon which is easy to hit using a finger or, on systems
 * without touch, a cursor. Based on the physical size of the display showing
 * window and the GUI scale set by user in OpenCPN.
 */
int GetIconSize(const wxWindow* window);

/** Height of title row and other things which are wide enough to hit easily. */
int GetRowHeight(const wxWindow* window);

/**
 * Invoke callbacks when user drags in window using a finger or the mouse.
 * Positions are in screen coordinates since the window itself might move.
 */
void BindDrag(wxWindow* window, std::function<void(wxPoint)> on_start,
              std::function<void(wxPoint)> on_drag,
              std::function<void()> on_end);

/** On Android, make the knob of a slider large enough for a finger. */
void SetTouchSlider(wxSlider* slider, int icon_size);

/** Return slider value when the knob is at position x in a slider. */
int SliderValue(int x, int width, int knob, int min, int max);

/**
 * Let user tap or drag anywhere in slider to move the knob there.
 * @param on_change Called when user has changed the value
 * @param on_end Called when user releases the knob.
 */
void BindTouchSlider(wxSlider* slider, std::function<void()> on_change,
                     std::function<void()> on_end);

/** Size of check boxes and radio buttons which are easy to hit by a finger. */
int GetIndicatorSize(const wxWindow* window);

/** On Android, make check boxes and radio buttons large enough for a finger. */
void SetTouchIndicators(wxWindow* window);

/** On Android, make all scroll bars in window wide enough for a finger. */
void SetTouchScrollBars(wxWindow* window);

/** Limit rect so that it's not larger than, and stays within the display. */
wxRect FitInDisplay(const wxRect& rect, const wxSize& display);

/** How a TitleRow or ResizeGrip accesses the window it belongs to. */
struct WindowFrame {
  std::function<wxRect()> get_rect;             //!< Position on screen, size
  std::function<void(const wxRect&)> set_rect;  //!< Move and/or resize
  std::function<void()> close;
};

/** Access a dialog. Closing a modal dialog is the same as Cancel. */
WindowFrame DialogFrame(wxDialog* dialog);

/** Access the floating pane containing window. */
WindowFrame PaneFrame(wxWindow* window, wxAuiManager* mgr,
                      std::function<void()> close);

/** Makes it possible to drag a window using a finger or the mouse. */
class DragHandler {
public:
  /**
   * Compute new position and size of the WindowFrame
   * @param start Rectangle when drag started.
   * @param delta Distance dragged since then.
   */
  using Compute = std::function<wxRect(const wxRect& start, wxPoint delta)>;

  /** @param handle The window to drag, must live as long as this object. */
  DragHandler(wxWindow* handle, WindowFrame frame, Compute compute);

  DragHandler(const DragHandler&) = delete;
  DragHandler& operator=(const DragHandler&) = delete;

private:
  const WindowFrame m_frame;
  const Compute m_compute;
  wxPoint m_start_pos;
  wxRect m_start_rect;
};

/** The caption, moves the window when dragged. */
class MoveHandle : public wxStaticText {
public:
  MoveHandle(wxWindow* parent, const wxString& caption,
             const WindowFrame& frame);

private:
  DragHandler m_drag_handler;
};

/** A caption used to move and a close button in the upper right corner. */
class TitleRow : public wxPanel {
public:
  TitleRow(wxWindow* parent, const wxString& caption, const WindowFrame& frame);
};

/** Icon in the lower right corner used to resize. */
class ResizeGrip : public wxStaticBitmap {
public:
  /** @param min_size Smallest size user can select. */
  ResizeGrip(wxWindow* parent, const wxSize& min_size,
             const WindowFrame& frame);

private:
  DragHandler m_drag_handler;
};

#endif  // VDR_TITLE_ROW_H_

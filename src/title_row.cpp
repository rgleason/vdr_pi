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

#include <algorithm>
#include <utility>

#include "title_row.h"

#include <wx/bmpbuttn.h>
#include <wx/display.h>
#include <wx/sizer.h>
#include <wx/utils.h>

#ifdef __ANDROID__
#include <QLabel>
#include <QString>
#include <QWidget>
#include <wx/qt/private/wxQtGesture.h>
#endif

#include "icons.h"
#include "ocpn_plugin.h"
#include "touch_size.h"

int GetIconSize(const wxWindow* window) {
  wxSize display = wxGetDisplaySize();
#ifdef __WXQT__
  // OpenCPN reports the size in mm of the longest side whatever orientation.
  int pixels = std::max(display.x, display.y);
  const double size_mm = kFingerSizeMm;
#else
  // The size in mm is for the monitor showing OpenCPN, which is not always
  // the primary one.
  if (wxWindow* canvas = GetOCPNCanvasWindow()) window = canvas;
  int index = window ? wxDisplay::GetFromWindow(window) : wxNOT_FOUND;
  if (index != wxNOT_FOUND) display = wxDisplay(index).GetGeometry().GetSize();
  int pixels = display.x;
  const double size_mm =
      IsTouchInterface_PlugIn() ? kFingerSizeMm : kCursorSizeMm;
#endif
  // The scale factor also reflects the display, use only what user has set.
  const double default_scale = GetOCPNGUIToolScaleFactor_PlugIn(0);
  const double user_scale =
      default_scale > 0 ? GetOCPNGUIToolScaleFactor_PlugIn() / default_scale
                        : 1.0;
  return IconSize(size_mm, PixelsPerMm(pixels, PlugInGetDisplaySizeMM()),
                  user_scale, std::min(display.x, display.y));
}

int GetRowHeight(const wxWindow* window) {
  return std::max(GetIconSize(window) * 7 / 10, window->GetCharHeight() + 4);
}

void SetTouchSlider(wxSlider* slider, int icon_size) {
#ifdef __ANDROID__
  const int knob = icon_size * 8 / 10;
  const int groove = std::max(knob / 5, 4);
  slider->GetHandle()->setStyleSheet(
      QString("QSlider::groove:horizontal { border: 1px solid #999999; "
              "background: #e6e6e6; height: %1px; border-radius: %2px; } "
              "QSlider::handle:horizontal { border: 1px solid #5c5c5c; "
              "background: #7cb0e9; width: %3px; margin: -%4px 0; "
              "border-radius: %5px; } "
              "QSlider::handle:horizontal:disabled { background: #d3d0cd; }")
          .arg(groove)
          .arg(groove / 2)
          .arg(knob)
          .arg((knob - groove) / 2)
          .arg(knob / 2));
  slider->SetMinSize(wxSize(3 * knob, knob + 4));
#endif
}

void SetTouchScrollBars(wxWindow* window) {
#ifdef __ANDROID__
  const int width = GetIconSize(window) * 6 / 10;
  QWidget* widget = window->GetHandle();
  widget->setStyleSheet(
      widget->styleSheet() +
      QString(" QScrollBar:vertical { background: #e6e6e6; width: %1px; } "
              "QScrollBar:horizontal { background: #e6e6e6; height: %1px; } "
              "QScrollBar::handle { background: #7cb0e9; "
              "border: 1px solid #5c5c5c; border-radius: %2px; } "
              "QScrollBar::handle:vertical { min-height: %3px; } "
              "QScrollBar::handle:horizontal { min-width: %3px; } "
              "QScrollBar::add-line, QScrollBar::sub-line "
              "{ width: 0px; height: 0px; }")
          .arg(width)
          .arg(width / 4)
          .arg(2 * width));
#endif
}

wxRect FitInDisplay(const wxRect& rect, const wxSize& display) {
  wxRect r(rect);
  r.width = std::min(r.width, display.x);
  r.height = std::min(r.height, display.y);
  r.x = std::max(0, std::min(r.x, display.x - r.width));
  r.y = std::max(0, std::min(r.y, display.y - r.height));
  return r;
}

WindowFrame DialogFrame(wxDialog* dialog) {
  return {[dialog] { return dialog->GetRect(); },
          [dialog](const wxRect& rect) { dialog->SetSize(rect); },
          [dialog] {
            if (dialog->IsModal())
              dialog->EndModal(wxID_CANCEL);
            else
              dialog->Close();
          }};
}

WindowFrame PaneFrame(wxWindow* window, wxAuiManager* mgr,
                      std::function<void()> close) {
  return {
      [window, mgr] {
        const wxAuiPaneInfo& pane = mgr->GetPane(window);
        return pane.IsOk() && pane.frame ? pane.frame->GetRect()
                                         : window->GetScreenRect();
      },
      [window, mgr](const wxRect& rect) {
        wxAuiPaneInfo& pane = mgr->GetPane(window);
        if (!pane.IsOk()) return;
        pane.FloatingPosition(rect.GetPosition()).FloatingSize(rect.GetSize());
        // Avoid wxAuiManager::Update(), it redraws also the chart.
        if (pane.frame) pane.frame->SetSize(rect);
      },
      std::move(close)};
}

/** Render SVG file as a square icon with given size in physical pixels. */
static wxBitmap LoadSvgIcon(const wxString& svg_path, int size) {
  // On Windows wxWidgets scales up plain bitmaps on high DPI displays. The
  // factor, <= 1.0, compensates for this.
  const int svg_size = static_cast<int>(size * OCPN_GetWinDIPScaleFactor());
  return GetBitmapFromSVGFile(svg_path, svg_size, svg_size);
}

DragHandler::DragHandler(wxWindow* handle, WindowFrame frame, Compute compute)
    : m_handle(handle),
      m_frame(std::move(frame)),
      m_compute(std::move(compute)),
      m_dragging(false) {
  auto on_mouse = [this](wxMouseEvent& ev) { OnMouse(ev); };
  handle->Bind(wxEVT_LEFT_DOWN, on_mouse);
  handle->Bind(wxEVT_LEFT_UP, on_mouse);
  handle->Bind(wxEVT_MOTION, on_mouse);
  handle->Bind(wxEVT_MOUSE_CAPTURE_LOST,
               [this](wxMouseCaptureLostEvent&) { m_dragging = false; });
#ifdef __ANDROID__
  // Depending on Qt a finger is seen either as a gesture or as a mouse. Both
  // use the same screen coordinates, so it does no harm if both show up.
  handle->GetHandle()->setAttribute(Qt::WA_AcceptTouchEvents);
  handle->GetHandle()->grabGesture(Qt::PanGesture);
  auto on_pan = [this](wxEvent& ev) {
    auto& pan = static_cast<wxQT_PanGestureEvent&>(ev);
    if (pan.GetState() == GestureStarted)
      StartDrag(pan.GetCursorPos());
    else if (pan.GetState() == GestureUpdated)
      DragTo(pan.GetCursorPos());
    else
      m_dragging = false;
  };
  handle->Bind(wxEventTypeTag<wxEvent>(wxEVT_QT_PANGESTURE), on_pan);
#endif
}

void DragHandler::StartDrag(const wxPoint& pos) {
  m_dragging = true;
  m_start_pos = pos;
  m_start_rect = m_frame.get_rect();
}

void DragHandler::DragTo(const wxPoint& pos) {
  if (!m_dragging) return;
  const wxRect rect = m_compute(m_start_rect, pos - m_start_pos);
  if (rect != m_frame.get_rect()) m_frame.set_rect(rect);
}

void DragHandler::OnMouse(wxMouseEvent& event) {
  // The window moves while dragging, only screen coordinates are useful.
  const wxPoint pos = m_handle->ClientToScreen(event.GetPosition());
  if (event.LeftDown()) {
    StartDrag(pos);
#ifndef __WXQT__  // Qt does this by itself
    if (!m_handle->HasCapture()) m_handle->CaptureMouse();
#endif
  } else if (event.LeftUp()) {
    m_dragging = false;
    if (m_handle->HasCapture()) m_handle->ReleaseMouse();
  } else if (event.LeftIsDown()) {
    DragTo(pos);
  }
}

MoveHandle::MoveHandle(wxWindow* parent, const wxString& caption,
                       const WindowFrame& frame)
    : wxStaticText(parent, wxID_ANY, caption, wxDefaultPosition, wxDefaultSize,
                   wxALIGN_CENTRE_HORIZONTAL | wxST_NO_AUTORESIZE),
      m_drag_handler(this, frame, [](const wxRect& start, wxPoint delta) {
        wxRect rect(start);
        rect.Offset(delta);
        return FitInDisplay(rect, wxGetDisplaySize());
      }) {
#ifdef __ANDROID__
  if (auto* text = qobject_cast<QLabel*>(GetHandle()))
    text->setAlignment(Qt::AlignCenter);
#endif
}

TitleRow::TitleRow(wxWindow* parent, const wxString& caption,
                   const WindowFrame& frame)
    : wxPanel(parent) {
  const wxSize button_size(GetIconSize(this), GetRowHeight(this));
  auto* sizer = new wxBoxSizer(wxHORIZONTAL);

  // The complete height can be dragged. A long caption should not make the
  // window wider.
  auto* handle = new MoveHandle(this, caption, frame);
  handle->SetMinSize(wxSize(2 * button_size.x, button_size.y));
  sizer->Add(handle, 1, wxEXPAND | wxRIGHT, 5);

  auto* button = new wxBitmapButton(
      this, wxID_ANY, LoadSvgIcon(g_svg_close, button_size.y * 8 / 10),
      wxDefaultPosition, button_size, wxBU_EXACTFIT);
  button->SetMinSize(button_size);
  button->SetToolTip(_("Close"));
  auto close = frame.close;
  button->Bind(wxEVT_BUTTON, [close](wxCommandEvent&) { close(); });
  sizer->Add(button, 0, wxALIGN_CENTER_VERTICAL);
  SetSizer(sizer);
}

/** Compute size when dragging the lower right corner. */
static wxRect Resize(const wxRect& start, const wxPoint& delta,
                     wxSize min_size) {
  const wxSize display = wxGetDisplaySize();
  // Don't jump if the window already is smaller than the minimum size.
  min_size.DecTo(start.GetSize());
  auto limit = [](int size, int min, int max) {
    return std::max(std::min(size, max), std::min(min, max));
  };
  wxRect rect(start);
  rect.width = limit(start.width + delta.x, min_size.x, display.x - start.x);
  rect.height = limit(start.height + delta.y, min_size.y, display.y - start.y);
  return rect;
}

ResizeGrip::ResizeGrip(wxWindow* parent, const wxSize& min_size,
                       const WindowFrame& frame)
    : wxStaticBitmap(parent, wxID_ANY,
                     LoadSvgIcon(g_svg_resize, GetIconSize(parent))),
      m_drag_handler(this, frame,
                     [min_size](const wxRect& start, wxPoint delta) {
                       return Resize(start, delta, min_size);
                     }) {
  const int size = GetIconSize(parent);
  SetMinSize(wxSize(size, size));
  SetToolTip(_("Resize"));
}

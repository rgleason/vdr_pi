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
#include <memory>
#include <utility>

#include "title_row.h"

#include <wx/bmpbuttn.h>
#include <wx/checkbox.h>
#include <wx/display.h>
#include <wx/filename.h>
#include <wx/image.h>
#include <wx/log.h>
#include <wx/math.h>
#include <wx/radiobut.h>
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

static int KnobSize(int icon_size) { return icon_size * 8 / 10; }

int GetIndicatorSize(const wxWindow* window) {
  return std::max(KnobSize(GetIconSize(window)), window->GetCharHeight());
}

int SliderValue(int x, int width, int knob, int min, int max) {
  if (width <= knob) return min;
  // The center of the knob is always at least half a knob from the sides.
  const double fraction = (x - knob / 2.0) / (width - knob);
  return min + wxRound(std::max(0.0, std::min(fraction, 1.0)) * (max - min));
}

void BindTouchSlider(wxSlider* slider, std::function<void()> on_change,
                     std::function<void()> on_end) {
  auto move = [=](wxPoint pos) {
    if (!slider->IsEnabled()) return;
    const int value = SliderValue(
        slider->ScreenToClient(pos).x, slider->GetClientSize().x,
        KnobSize(GetIconSize(slider)), slider->GetMin(), slider->GetMax());
    if (value == slider->GetValue()) return;
    slider->SetValue(value);
    on_change();
  };
  BindDrag(slider, move, move, std::move(on_end));
}

#ifdef __ANDROID__
/**
 * Add rules to the style sheet of widget. Qt ignores all of a style sheet
 * having both rules and declarations without a selector, so make these a rule.
 */
static void AddStyle(QWidget* widget, const QString& rules) {
  QString style = widget->styleSheet();
  if (!style.trimmed().isEmpty() && !style.contains('{')) {
    style = QString(widget->metaObject()->className()) + " { " + style + " }";
  }
  widget->setStyleSheet(style + " " + rules);
}

/** Set style of all check boxes and radio buttons in window. */
static void SetIndicatorStyle(wxWindow* window, const QString& style) {
  for (wxWindow* child : window->GetChildren()) {
    if (dynamic_cast<wxCheckBox*>(child) ||
        dynamic_cast<wxRadioButton*>(child)) {
      // Set it here rather than in the dialog, nothing can override this.
      QWidget* widget = child->GetHandle();
      const int old_height = widget->sizeHint().height();
      widget->setStyleSheet(style);
      wxLogMessage("VDR: \"%s\" height %d -> %d", child->GetLabel(), old_height,
                   widget->sizeHint().height());
    } else {
      SetIndicatorStyle(child, style);
    }
  }
}

/** Render SVG as a PNG file, required by Qt style sheets. */
static QString MakeStyleIcon(const wxString& svg_path, int size, bool enabled) {
  wxFileName name(svg_path);
  const wxString dir = *GetpPrivateApplicationDataLocation() + "/vdr_icons";
  if (!wxDirExists(dir)) wxMkdir(dir);
  name.SetPath(dir);
  name.SetFullName(name.GetName() + (enabled ? "" : "_disabled") + ".png");
  wxImage image = GetBitmapFromSVGFile(svg_path, size, size).ConvertToImage();
  if (!enabled && image.IsOk()) image = image.ConvertToDisabled(200);
  if (!image.IsOk() || !image.SaveFile(name.GetFullPath(), wxBITMAP_TYPE_PNG)) {
    wxLogWarning("VDR: cannot create icon %s", name.GetFullPath());
    return "";
  }
  return QString::fromUtf8(name.GetFullPath().ToUTF8().data());
}
#endif

void SetTouchIndicators(wxWindow* window) {
#ifdef __ANDROID__
  const int size = GetIndicatorSize(window);
  QString style;
  auto add = [&](const char* widget, const char* state, const wxString& svg,
                 bool enabled) {
    const QString path = MakeStyleIcon(svg, size, enabled);
    if (path.isEmpty()) return false;
    style += QString("%1::indicator:%2%3 { image: url(\"%4\"); } ")
                 .arg(widget)
                 .arg(state)
                 .arg(enabled ? "" : ":disabled")
                 .arg(path);
    return true;
  };
  bool ok = true;
  for (bool enabled : {true, false}) {
    ok = ok && add("QCheckBox", "checked", g_svg_check_on, enabled) &&
         add("QCheckBox", "unchecked", g_svg_check_off, enabled) &&
         add("QRadioButton", "checked", g_svg_radio_on, enabled) &&
         add("QRadioButton", "unchecked", g_svg_radio_off, enabled);
  }
  if (!ok) style.clear();  // Use the default look, but still the large size.
  const QString size_style =
      QString(
          "QCheckBox, QRadioButton { spacing: %1px; } "
          "QCheckBox::indicator, QRadioButton::indicator "
          "{ width: %2px; height: %2px; } ")
          .arg(size / 4)
          .arg(size);
  wxLogMessage("VDR: indicator size %d, icons %s, dialog style \"%s\"", size,
               ok ? "ok" : "missing",
               wxString::FromUTF8(
                   window->GetHandle()->styleSheet().toUtf8().constData()));
  SetIndicatorStyle(window, size_style + style);
#endif
}

void SetTouchSlider(wxSlider* slider, int icon_size) {
#ifdef __ANDROID__
  const int knob = KnobSize(icon_size);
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
  AddStyle(
      window->GetHandle(),
      QString("QScrollBar:vertical { background: #e6e6e6; width: %1px; } "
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

void BindDrag(wxWindow* window, std::function<void(wxPoint)> on_start,
              std::function<void(wxPoint)> on_drag,
              std::function<void()> on_end) {
  auto dragging = std::make_shared<bool>(false);
  auto start = [=](const wxPoint& pos) {
    *dragging = true;
    on_start(pos);
  };
  auto drag = [=](const wxPoint& pos) {
    if (*dragging) on_drag(pos);
  };
  auto end = [=] {
    if (*dragging) on_end();
    *dragging = false;
  };
  auto on_mouse = [=](wxMouseEvent& event) {
    // The window might move while dragging, only screen coordinates are useful.
    const wxPoint pos = window->ClientToScreen(event.GetPosition());
    if (event.LeftDown() || event.LeftDClick()) {
      start(pos);
#ifndef __WXQT__  // Qt does this by itself
      if (!window->HasCapture()) window->CaptureMouse();
#endif
    } else if (event.LeftUp()) {
      if (window->HasCapture()) window->ReleaseMouse();
      end();
    } else if (event.LeftIsDown()) {
      drag(pos);
    }
  };
  window->Bind(wxEVT_LEFT_DOWN, on_mouse);
  window->Bind(wxEVT_LEFT_DCLICK, on_mouse);
  window->Bind(wxEVT_LEFT_UP, on_mouse);
  window->Bind(wxEVT_MOTION, on_mouse);
  window->Bind(wxEVT_MOUSE_CAPTURE_LOST,
               [=](wxMouseCaptureLostEvent&) { end(); });
#ifdef __ANDROID__
  // Depending on Qt a finger is seen either as a gesture or as a mouse. Both
  // use the same screen coordinates, so it does no harm if both show up.
  window->GetHandle()->setAttribute(Qt::WA_AcceptTouchEvents);
  window->GetHandle()->grabGesture(Qt::PanGesture);
  auto on_pan = [=](wxEvent& ev) {
    auto& pan = static_cast<wxQT_PanGestureEvent&>(ev);
    if (pan.GetState() == GestureStarted)
      start(pan.GetCursorPos());
    else if (pan.GetState() == GestureUpdated)
      drag(pan.GetCursorPos());
    else
      end();
  };
  window->Bind(wxEventTypeTag<wxEvent>(wxEVT_QT_PANGESTURE), on_pan);
#endif
}

DragHandler::DragHandler(wxWindow* handle, WindowFrame frame, Compute compute)
    : m_frame(std::move(frame)), m_compute(std::move(compute)) {
  BindDrag(
      handle,
      [this](wxPoint pos) {
        m_start_pos = pos;
        m_start_rect = m_frame.get_rect();
      },
      [this](wxPoint pos) {
        const wxRect rect = m_compute(m_start_rect, pos - m_start_pos);
        if (rect != m_frame.get_rect()) m_frame.set_rect(rect);
      },
      [] {});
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

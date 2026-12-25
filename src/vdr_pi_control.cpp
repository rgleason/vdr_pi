/***************************************************************************
 *   Copyright (C) 2011 Jean-Eudes Onfray                                  *
 *   Copyright (C) 2025 Sebastian Rosset                                   *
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
#include <cstdint>

#include <wx/bmpbuttn.h>
#include <wx/colour.h>
#include <wx/filename.h>
#include <wx/gdicmn.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/statbox.h>

#include "vdr_pi_control.h"
#include "vdr_pi.h"
#include "file_list_dialog.h"
#include "icons.h"
#include "title_row.h"

// Functions: a static string would be initiated before translations are loaded.
static wxString BadVdrFormatMsg() {
  return _(R"(This file seems to not be recorded by Data Monitor
in VDR mode. You might want to change the Replay
preferences to better match it )");
}

static wxString BadNonVdrFormatMsg() {
  return _(R"(This file seems to be recorded by Data Monitor
in VDR mode. You might want to adjust the Replay
preferences to "Use loopback driver" to be able to
play it.)");
}

bool VdrControl::LoadFile(const wxString& current_file) {
  bool status = true;
  wxString error;
  UpdatePlaybackStatus(_("Stopped"));
  UpdateNetworkStatus("");
  if (m_record_play_mgr->LoadFile(current_file, &error)) {
    bool has_valid_timestamps;
    bool success =
        m_record_play_mgr->ScanFileTimestamps(has_valid_timestamps, error);
    UpdateFileLabel(current_file);
    if (!success) {
      UpdateFileStatus(error);
      status = false;
    } else {
      UpdateFileStatus(_("File loaded successfully"));
    }
    m_progress_slider->SetValue(0);
    UpdateControls();
  } else {
    // If loading fails, clear the saved filename
    m_record_play_mgr->ClearInputFile();
    UpdateFileLabel("");
    UpdateFileStatus(error);
    UpdateControls();
    status = false;
  }
  return status;
}

VdrControl::VdrControl(wxWindow* parent,
                       std::shared_ptr<RecordPlayMgr> record_play_mgr)
    : wxWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
               wxBORDER_NONE, "VDR Control"),
      m_record_play_mgr(std::move(record_play_mgr)),
      m_is_dragging(false),
      m_was_playing_before_drag(false) {
  wxColour cl;
  GetGlobalColor("DILG1", &cl);
  wxWindow::SetBackgroundColour(cl);

  // Use the font configured in OpenCPN; child controls inherit it.
  const wxFont* font = GetOCPNScaledFont_PlugIn(_("Dialog"));
  if (font && font->IsOk()) SetFont(*font);

  CreateControls();
#if wxCHECK_VERSION(3, 1, 3)
  Bind(wxEVT_DPI_CHANGED, [&](wxDPIChangedEvent& ev) {
    ev.Skip();
    // Run after wxWidgets has done its own rescaling of the controls.
    CallAfter([&] {
      ComputeSizes();
      ApplySizes();
    });
  });
#endif

  // Check if there's already a file loaded from config
  wxString current_file = m_record_play_mgr->GetInputFile();
  if (!current_file.IsEmpty()) {
    // Try to load the file
    LoadFile(current_file);
  } else {
    UpdateFileStatus(_("No file loaded"));
  }
  UpdatePlaybackStatus(_("Stopped"));
  Bind(wxEVT_CLOSE_WINDOW, [](wxCloseEvent&) { std::cout << "Close\n"; });
}

void VdrControl::ComputeSizes() {
  m_button_size = GetIconSize(this);
  // On Windows wxWidgets scales up plain bitmaps on high DPI displays. The
  // factor, <= 1.0, compensates for this.
  m_svg_size = static_cast<int>(m_button_size * OCPN_GetWinDIPScaleFactor());
}

void VdrControl::ApplySizes() {
  const wxSize button_size(m_button_size, m_button_size);
  m_settings_btn->SetMinSize(button_size);
  m_load_btn->SetMinSize(button_size);
  m_play_pause_btn->SetMinSize(button_size);
  SetTouchSlider(m_progress_slider, m_button_size);
  SetTouchSlider(m_speed_slider, m_button_size);
  m_settings_btn->SetBitmapLabel(
      GetBitmapFromSVGFile(g_svg_settings, m_svg_size, m_svg_size));
  m_load_btn->SetBitmapLabel(
      GetBitmapFromSVGFile(g_svg_file_open, m_svg_size, m_svg_size));

  // Make room for the complete timestamp, but stay within the display.
  int text_width =
      GetTextExtent(_("Date and Time: ") + "0000-00-00 00:00:00 UTC").x;
  if (kOwnTitleRow) text_width += m_button_size;  // The resize grip
  const wxSize display = wxGetDisplaySize();
  int min_width = std::min(text_width + 2 * GetCharWidth(), display.x * 9 / 10);
  m_body->GetSizer()->SetMinSize(wxSize(min_width, -1));

  UpdateControls();  // Sets the play/pause icon.
  if (m_body != this) {
    // A scrolled window does not request space for its contents, do it here.
    // Leave room for the title and bottom rows.
    wxSize body_size = m_body->GetSizer()->GetMinSize();
    body_size.DecTo(wxSize(display.x, display.y - 3 * m_button_size));
    m_body->SetMinSize(body_size);
    // Qt does not show the value of a slider, do it here. Avoid that the
    // slider moves when the number of digits changes.
    m_speed_label->SetMinSize(
        wxSize(m_speed_label->GetTextExtent(_("Speed:") + " 1000x").x, -1));
    // Long messages should be cut off rather than push the sliders outside.
    for (wxStaticText* label :
         {m_file_status_lbl, m_network_status_lbl, m_playback_status_lbl})
      label->SetMinSize(wxSize(m_button_size, label->GetCharHeight()));
    m_body->FitInside();
  }
  UpdateSpeedLabel();
  GetSizer()->Fit(this);
  // From now on follow the width of the window, whatever size it is given.
  if (m_body != this) {
    m_body->GetSizer()->SetMinSize(wxSize(0, 0));
    m_body->SetVirtualSize(1, m_body->GetSizer()->GetMinSize().y);
    // Qt might show the scroll bar, making the window narrower, afterwards.
    m_body->CallAfter([this] { m_body->Layout(); });
  }
}

void VdrControl::CreateControls() {
  // Main vertical sizer
  auto* main_sizer = new wxBoxSizer(wxVERTICAL);

  ComputeSizes();
  if (kOwnTitleRow) {
    // User can make the window smaller than its contents, which then scrolls.
    // Only vertically, a long filename should not push the sliders outside.
    auto* scrolled = new wxScrolledWindow(this);
    scrolled->SetScrollRate(0, 5);
    scrolled->SetBackgroundColour(GetBackgroundColour());
    m_body = scrolled;
  } else {
    m_body = this;
  }
  const wxSize buttonDimension(m_button_size, m_button_size);

  // File information section
  auto* file_sizer = new wxBoxSizer(wxHORIZONTAL);

  // Settings button
  m_settings_btn = new wxBitmapButton(
      m_body, wxID_ANY,
      GetBitmapFromSVGFile(g_svg_settings, m_svg_size, m_svg_size),
      wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
  m_settings_btn->SetToolTip(_("Settings"));
  m_settings_btn->Bind(wxEVT_BUTTON,
                       [&](wxCommandEvent& ev) { OnSettingsButton(ev); });
  file_sizer->Add(m_settings_btn, 0, wxALL, 2);

  // Load button
  m_load_btn = new wxBitmapButton(
      m_body, wxID_ANY,
      GetBitmapFromSVGFile(g_svg_file_open, m_svg_size, m_svg_size),
      wxDefaultPosition, buttonDimension, wxBU_EXACTFIT);
  m_load_btn->SetToolTip(_("Load VDR File"));
  m_load_btn->Bind(wxEVT_BUTTON, [&](wxCommandEvent& ev) { OnLoadButton(ev); });

  file_sizer->Add(m_load_btn, 0, wxALL, 2);

  m_file_label = new wxStaticText(m_body, wxID_ANY, _("No file loaded"),
                                  wxDefaultPosition, wxDefaultSize,
                                  wxST_ELLIPSIZE_START | wxST_NO_AUTORESIZE);
  // A long filename is cut off instead of making the dialog wider.
  if (kOwnTitleRow) m_file_label->SetMinSize(wxSize(2 * m_button_size, -1));
  file_sizer->Add(m_file_label, 1, wxALL | wxALIGN_CENTER_VERTICAL, 2);

  main_sizer->Add(file_sizer, 0, wxEXPAND | wxALL, 4);

  // Play controls and progress in one row
  auto* control_sizer = new wxBoxSizer(wxHORIZONTAL);

  // Play button setup
  m_play_btn_tooltip = _("Start Playback");
  m_pause_btn_tooltip = _("Pause Playback");
  m_stop_btn_tooltip = _("End of File");

  m_play_pause_btn = new wxBitmapButton(
      m_body, wxID_ANY,
      GetBitmapFromSVGFile(g_svg_play_circle, m_svg_size, m_svg_size),
      wxDefaultPosition, buttonDimension, wxBU_EXACTFIT);
  m_play_pause_btn->SetToolTip(m_play_btn_tooltip);
  m_play_pause_btn->Bind(wxEVT_BUTTON,
                         [&](wxCommandEvent& ev) { OnPlayPauseButton(ev); });
  control_sizer->Add(m_play_pause_btn, 0, wxALL, 3);

  // Progress slider in the same row as play button
  m_progress_slider =
      new wxSlider(m_body, wxID_ANY, 0, 0, 1000, wxDefaultPosition,
                   wxDefaultSize, wxSL_HORIZONTAL | wxSL_BOTTOM);
  if (kOwnTitleRow) {
    BindTouchSlider(
        m_progress_slider, [&] { OnProgressSliderUpdated(); },
        [&] { OnProgressSliderEndDrag(); });
  } else {
    m_progress_slider->Bind(wxEVT_SCROLL_THUMBTRACK, [&](wxScrollEvent& ev) {
      OnProgressSliderUpdated();
      ev.Skip();
    });
    // Released after dragging, clicked beside the knob or using keyboard.
    auto on_moved = [&](wxScrollEvent& ev) {
      OnProgressSliderUpdated();
      OnProgressSliderEndDrag();
      ev.Skip();
    };
    m_progress_slider->Bind(wxEVT_SCROLL_THUMBRELEASE, on_moved);
    m_progress_slider->Bind(wxEVT_SCROLL_TOP, on_moved);
    m_progress_slider->Bind(wxEVT_SCROLL_BOTTOM, on_moved);
    m_progress_slider->Bind(wxEVT_SCROLL_LINEUP, on_moved);
    m_progress_slider->Bind(wxEVT_SCROLL_LINEDOWN, on_moved);
    m_progress_slider->Bind(wxEVT_SCROLL_PAGEUP, on_moved);
    m_progress_slider->Bind(wxEVT_SCROLL_PAGEDOWN, on_moved);
  }

  control_sizer->Add(m_progress_slider, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT,
                     kOwnTitleRow ? 2 * GetCharWidth() : 0);
  main_sizer->Add(control_sizer, 0, wxEXPAND | wxALL, 4);

  // Time label, below the scrolled part if there is one.
  m_time_label = new wxStaticText(kOwnTitleRow ? this : m_body, wxID_ANY,
                                  _("Date and Time: ") + "--");
  if (!kOwnTitleRow) main_sizer->Add(m_time_label, 0, wxEXPAND | wxALL, 4);

  // Speed control
  auto* speed_sizer = new wxBoxSizer(wxHORIZONTAL);
  m_speed_label = new wxStaticText(m_body, wxID_ANY, _("Speed:"));
  speed_sizer->Add(m_speed_label, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 3);
  m_speed_slider =
      new wxSlider(m_body, wxID_ANY, 1, 1, 1000, wxDefaultPosition,
                   wxDefaultSize, wxSL_HORIZONTAL | wxSL_VALUE_LABEL);
  if (kOwnTitleRow)
    BindTouchSlider(m_speed_slider, [&] { OnSpeedSliderUpdated(); }, [] {});
  else
    m_speed_slider->Bind(wxEVT_SLIDER,
                         [&](wxCommandEvent&) { OnSpeedSliderUpdated(); });
  speed_sizer->Add(m_speed_slider, 1, wxRIGHT | wxEXPAND,
                   kOwnTitleRow ? 2 * GetCharWidth() : 0);
  main_sizer->Add(speed_sizer, 0, wxEXPAND | wxALL, 4);

  // Add status panel
  auto* status_box = new wxStaticBox(m_body, wxID_ANY, _("Status"));
  auto* status_sizer = new wxStaticBoxSizer(status_box, wxVERTICAL);

  // File status
  auto* file_status_sizer = new wxBoxSizer(wxHORIZONTAL);
  file_status_sizer->Add(new wxStaticText(m_body, wxID_ANY, _("File: ")), 0,
                         wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);
  m_file_status_lbl =
      new wxStaticText(m_body, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                       kOwnTitleRow ? wxST_NO_AUTORESIZE : 0);
  file_status_sizer->Add(m_file_status_lbl, 1, wxALIGN_CENTER_VERTICAL);
  status_sizer->Add(file_status_sizer, 0, wxEXPAND | wxALL, 5);

  // Network status
  auto* network_status_sizer = new wxBoxSizer(wxHORIZONTAL);
  network_status_sizer->Add(new wxStaticText(m_body, wxID_ANY, _("Network: ")),
                            0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);
  m_network_status_lbl =
      new wxStaticText(m_body, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                       kOwnTitleRow ? wxST_NO_AUTORESIZE : 0);
  network_status_sizer->Add(m_network_status_lbl, 1, wxALIGN_CENTER_VERTICAL);
  status_sizer->Add(network_status_sizer, 0, wxEXPAND | wxALL, 5);

  // Playback status
  auto* playback_status_sizer = new wxBoxSizer(wxHORIZONTAL);
  playback_status_sizer->Add(
      new wxStaticText(m_body, wxID_ANY, _("Playback: ")), 0,
      wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);
  m_playback_status_lbl =
      new wxStaticText(m_body, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                       kOwnTitleRow ? wxST_NO_AUTORESIZE : 0);
  playback_status_sizer->Add(m_playback_status_lbl, 1, wxALIGN_CENTER_VERTICAL);
  status_sizer->Add(playback_status_sizer, 0, wxEXPAND | wxALL, 5);

  main_sizer->Add(status_sizer, 0, wxEXPAND | wxALL, 5);

  m_body->SetSizer(main_sizer);
  if (kOwnTitleRow) AddTitleRow();
  SetTouchScrollBars(this);

  // Initial state
  ApplySizes();
  Hide();
}

void VdrControl::AddTitleRow() {
  const WindowFrame frame =
      PaneFrame(this, GetFrameAuiManager(), [this] { ClosePane(); });
  auto* bottom_sizer = new wxBoxSizer(wxHORIZONTAL);
  bottom_sizer->Add(m_time_label, 1, wxALIGN_CENTER_VERTICAL | wxLEFT, 4);
  const wxSize min_size(5 * m_button_size, 4 * m_button_size);
  bottom_sizer->Add(new ResizeGrip(this, min_size, frame));

  auto* sizer = new wxBoxSizer(wxVERTICAL);
  sizer->Add(new TitleRow(this, _("Voyage Data Recorder"), frame), 0, wxEXPAND);
  sizer->Add(m_body, 1, wxEXPAND);
  sizer->Add(bottom_sizer, 0, wxEXPAND);
  SetSizer(sizer);
}

void VdrControl::ClosePane() {
  if (m_record_play_mgr->IsPlaying()) PausePlayback();
  GetFrameAuiManager()->GetPane(this).Hide();
  GetFrameAuiManager()->Update();
  m_record_play_mgr->SetToolbarToolStatus();
}

void VdrControl::UpdateSpeedLabel() {
  if (kOwnTitleRow)
    m_speed_label->SetLabel(
        _("Speed:") + wxString::Format(" %dx", m_speed_slider->GetValue()));
}

void VdrControl::SetSpeedMultiplier(int value) {
  value = std::max(value, m_speed_slider->GetMin());
  value = std::min(value, m_speed_slider->GetMax());
  m_speed_slider->SetValue(value);
  UpdateSpeedLabel();
}

void VdrControl::UpdateTimeLabel() {
  if (m_record_play_mgr->GetCurrentTimestamp().IsValid()) {
    wxString time_str = m_record_play_mgr->GetCurrentTimestamp().Format(
        "%Y-%m-%d %H:%M:%S UTC", wxDateTime::UTC);
    m_time_label->SetLabel(_("Date and Time: ") + time_str);
  } else {
    m_time_label->SetLabel(_("Date and Time: ") + "--");
  }
}

wxString VdrControl::SelectFile() {
  wxString file;
  wxString init_directory = "";
  if (kOwnTitleRow) {
    // Some OpenCPN versions for Android can only select directories, or return
    // before the user has selected anything. Hence, use our own list.
    init_directory = *GetpPrivateApplicationDataLocation();
    const wxString vdr_dir = init_directory + "/VDR";
    if (!wxDirExists(vdr_dir)) wxMkdir(vdr_dir);
    std::vector<PlaybackDir> dirs = {{vdr_dir, "", true},
                                     {init_directory, "vdr_*", false}};
    const wxString recording_dir = m_record_play_mgr->GetRecordingDir();
    for (const char* pattern : {"*.txt", "*.csv", "*.nmea", "*.log"}) {
      // The default directory contains also logs and more from OpenCPN.
      if (!wxFileName::DirName(recording_dir)
               .SameAs(wxFileName::DirName(init_directory)))
        dirs.push_back({recording_dir, pattern, false});
    }
    FileListDialog dialog(GetOCPNCanvasWindow(), FindPlaybackFiles(dirs),
                          vdr_dir);
    const int response = dialog.ShowModal();
    if (response == wxID_OK) return dialog.GetPath();
    if (response != FileListDialog::kBrowse) return "";
  }
  int response = PlatformFileSelectorDialog(GetOCPNCanvasWindow(), &file,
                                            _("Select Playback File"),
                                            init_directory, "", "*.*");
  if (response != wxID_OK) return "";
  if (file.empty() || !wxFileExists(file)) {
    OCPNMessageBox_PlugIn(
        GetOCPNCanvasWindow(),
        _("OpenCPN did not return any file. Copy it to the VDR folder and "
          "select it in the list instead."));
    return "";
  }
  return file;
}

void VdrControl::OnLoadButton(wxCommandEvent& event) {
  // Stop any current playback
  if (m_record_play_mgr->IsPlaying()) {
    StopPlayback();
  }

  const wxString file = SelectFile();
  if (file.empty()) return;

  bool is_vdrfile = DataMonitorReplayMgr::IsVdrFormat(file.ToStdString());
  if (m_record_play_mgr->IsUsingLoopback()) {
    if (!is_vdrfile)
      OCPNMessageBox_PlugIn(GetOCPNCanvasWindow(), BadVdrFormatMsg());
  } else {
    if (is_vdrfile)
      OCPNMessageBox_PlugIn(GetOCPNCanvasWindow(), BadNonVdrFormatMsg());
  }
  LoadFile(file);
}

void VdrControl::OnProgressSliderUpdated() {
  if (!m_is_dragging) {
    m_is_dragging = true;
    m_was_playing_before_drag = m_record_play_mgr->IsPlaying();
    if (m_was_playing_before_drag) {
      PausePlayback();
    }
  }
  if (m_record_play_mgr->GetFirstTimestamp().IsValid() &&
      m_record_play_mgr->GetLastTimestamp().IsValid()) {
    // Update time display while dragging but don't seek yet
    double fraction = m_progress_slider->GetValue() / 1000.0;
    wxTimeSpan total_span = m_record_play_mgr->GetLastTimestamp() -
                            m_record_play_mgr->GetFirstTimestamp();
    wxTimeSpan current_span =
        wxTimeSpan::Seconds((total_span.GetSeconds().ToDouble() * fraction));
    m_record_play_mgr->SetCurrentTimestamp(
        m_record_play_mgr->GetFirstTimestamp() + current_span);
    UpdateTimeLabel();
  }
}

void VdrControl::OnProgressSliderEndDrag() {
  if (!m_is_dragging) return;  // Released without moving
  double fraction = m_progress_slider->GetValue() / 1000.0;
  m_record_play_mgr->SeekToFraction(fraction);
  // Reset the end-of-file state when user drags the slider, the button should
  // change to "play" state.
  m_record_play_mgr->ResetEndOfFile();
  if (m_was_playing_before_drag) {
    StartPlayback();
  }
  m_is_dragging = false;
  UpdateControls();
}

void VdrControl::UpdateControls() {
  bool has_file = !m_record_play_mgr->GetInputFile().IsEmpty();
  bool is_recording = m_record_play_mgr->IsRecording();
  bool is_playing = m_record_play_mgr->IsPlaying();
  bool is_at_end = has_file && m_record_play_mgr->IsAtFileEnd();

  // Update the play/pause/stop button appearance
  if (is_at_end) {
    m_play_pause_btn->SetBitmapLabel(
        GetBitmapFromSVGFile(g_svg_stop_circle, m_svg_size, m_svg_size));
    m_play_pause_btn->SetToolTip(m_stop_btn_tooltip);
    m_progress_slider->SetValue(1000);
    UpdateFileStatus(_("End of file"));
  } else {
    m_play_pause_btn->SetBitmapLabel(GetBitmapFromSVGFile(
        is_playing ? g_svg_pause_circle : g_svg_play_circle, m_svg_size,
        m_svg_size));
    m_play_pause_btn->SetToolTip(is_playing ? m_pause_btn_tooltip
                                            : m_play_btn_tooltip);
    if (m_record_play_mgr->IsError()) UpdateFileStatus(_("Error"));
  }

  // Enable/disable controls based on state
  m_load_btn->Enable(!is_recording && !is_playing);
  m_play_pause_btn->Enable(has_file && !is_recording);
  m_settings_btn->Enable(!is_playing && !is_recording);
  m_progress_slider->Enable(has_file && !is_recording);

  // Update toolbar state
  m_record_play_mgr->SetToolbarToolStatus();

  // Update time display
  if (has_file && m_record_play_mgr->GetCurrentTimestamp().IsValid()) {
    wxString time_str = m_record_play_mgr->GetCurrentTimestamp().Format(
        "%Y-%m-%d %H:%M:%S UTC", wxDateTime::UTC);
    m_time_label->SetLabel(_("Date and Time: ") + time_str);
  } else {
    m_time_label->SetLabel(_("Date and Time: ") + "--");
  }

  if (!is_playing && is_at_end)
    UpdatePlaybackStatus(_("Stopped"));
  else if (is_playing)
    UpdatePlaybackStatus(_("Playing"));
  else if (m_playback_status_lbl->GetLabel() == _("Playing"))
    UpdatePlaybackStatus(_("Paused"));
  Layout();
  if (m_body != this) m_body->Layout();
}

double VdrControl::GetSpeedMultiplier() const {
  return m_speed_slider->GetValue();
}

void VdrControl::UpdateFileLabel(const wxString& filename) {
  if (filename.IsEmpty()) {
    m_file_label->SetLabel(_("No file loaded"));
  } else {
    wxFileName fn(filename);
    m_file_label->SetLabel(fn.GetFullName());
  }
  m_file_label->GetParent()->Layout();
}

// Unused, to be removed
void VdrControl::StartPlayback() {
  wxString file_status;
  m_record_play_mgr->StartPlayback(file_status);
  if (m_record_play_mgr->IsPlaying()) UpdatePlaybackStatus(_("Playing"));
  if (!file_status.empty()) UpdateFileStatus(file_status);
}

// Unused, to be removed
void VdrControl::PausePlayback() {
  m_record_play_mgr->PausePlayback();
  UpdatePlaybackStatus(_("Paused"));
}

// Unused, to be removed
void VdrControl::StopPlayback() {
  m_record_play_mgr->StopPlayback();
  UpdatePlaybackStatus(_("Stopped"));
}

void VdrControl::OnPlayPauseButton(wxCommandEvent& event) {
  if (!m_record_play_mgr->IsPlaying()) {
    if (m_record_play_mgr->GetInputFile().IsEmpty()) {
      UpdateFileStatus(_("No file selected"));
      return;
    }

    // If we're at the end, restart from beginning
    if (m_record_play_mgr->IsAtFileEnd()) {
      StopPlayback();
    }
    StartPlayback();
  } else {
    PausePlayback();
  }
  UpdateControls();
}

void VdrControl::OnDataFormatRadioButton(wxCommandEvent& event) {
  // Radio button state is tracked by wx, we just need to handle any
  // format-specific UI updates here if needed in the future
}

void VdrControl::OnSettingsButton(wxCommandEvent& event) {
  m_record_play_mgr->ShowPreferencesDialogNative(this);
  event.Skip();
}

void VdrControl::OnSpeedSliderUpdated() {
  UpdateSpeedLabel();
  if (m_record_play_mgr->IsPlaying()) {
    m_record_play_mgr->AdjustPlaybackBaseTime();
  }
}

void VdrControl::SetProgress(double fraction) {
  // Update slider position (0-1000 range)
  int slider_pos = wxRound(fraction * 1000);
  m_progress_slider->SetValue(slider_pos);

  if (m_record_play_mgr->GetFirstTimestamp().IsValid() &&
      m_record_play_mgr->GetLastTimestamp().IsValid()) {
    // Calculate and set current timestamp based on the fraction
    wxTimeSpan total_span = m_record_play_mgr->GetLastTimestamp() -
                            m_record_play_mgr->GetFirstTimestamp();
    double seconds = total_span.GetSeconds().ToDouble() * fraction;
    wxTimeSpan current_span = wxTimeSpan::Seconds(std::round(seconds));
    m_record_play_mgr->SetCurrentTimestamp(
        m_record_play_mgr->GetFirstTimestamp() + current_span);

    // Update time display
    UpdateTimeLabel();
  }
}

void VdrControl::SetColorScheme(PI_ColorScheme cs) {
  wxColour cl;
  GetGlobalColor("DILG1", &cl);
  SetBackgroundColour(cl);
  if (m_body != this) m_body->SetBackgroundColour(cl);

  Refresh(false);
}

void VdrControl::UpdateFileStatus(const wxString& status) {
  if (m_file_status_lbl) {
    m_file_status_lbl->SetLabel(status);
  }
}

void VdrControl::UpdateNetworkStatus(const wxString& status) {
  if (m_network_status_lbl) {
    m_network_status_lbl->SetLabel(status);
  }
}

void VdrControl::UpdatePlaybackStatus(const wxString& status) {
  if (m_playback_status_lbl) {
    m_playback_status_lbl->SetLabel(status);
  }
}

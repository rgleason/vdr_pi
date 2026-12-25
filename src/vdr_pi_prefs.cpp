/**************************************************************************
 *   Copyright (C) 2024 by David S. Register                               *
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

#include <wx/log.h>
#include <wx/notebook.h>
#include <wx/sizer.h>
#include <wx/statbox.h>

#ifndef __WXQT__
#include <wx/display.h>
#endif

#include "vdr_pi_prefs.h"

#include "ocpn_plugin.h"
#include "title_row.h"
#include "vdr_pi_prefs_net.h"

// Android screens are small, use a more compact layout there.
static const int kBorder = kOwnTitleRow ? 2 : 5;
static const int kPairLayout = kOwnTitleRow ? wxHORIZONTAL : wxVERTICAL;

static const int kInternalRadioId = wxWindow::NewControlId();
static const int kLoopbackRadioId = wxWindow::NewControlId();
static const int kNetworkRadioId = wxWindow::NewControlId();

VdrPrefsDialog::VdrPrefsDialog(
    wxWindow* parent, wxWindowID id, VdrDataFormat format,
    const wxString& recordingDir, bool log_rotate, int log_rotate_interval,
    bool auto_start_recording, bool use_speed_threshold, double speed_threshold,
    int stop_delay, const VdrProtocolSettings& protocols)
    : wxDialog(parent, id, _("VDR Preferences"), wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_format(format),
      m_recording_dir(recordingDir),
      m_log_rotate(log_rotate),
      m_log_rotate_interval(log_rotate_interval),
      m_auto_start_recording(auto_start_recording),
      m_use_speed_threshold(use_speed_threshold),
      m_speed_threshold(speed_threshold),
      m_stop_delay(stop_delay),
      m_protocols(protocols) {
  // Use the font configured in OpenCPN; child controls inherit it.
  const wxFont* font = GetOCPNScaledFont_PlugIn(_("Dialog"));
  if (font && font->IsOk()) SetFont(*font);

  CreateControls();
  SetTouchIndicators(this);
  if (kOwnTitleRow) SetTouchSizes(this, GetRowHeight(this));
  SetTouchScrollBars(this);

  wxSize available = wxGetClientDisplayRect().GetSize();
#ifndef __WXQT__
  int display = parent ? wxDisplay::GetFromWindow(parent) : wxNOT_FOUND;
  if (display != wxNOT_FOUND)
    available = wxDisplay(display).GetClientArea().GetSize();
#endif
  // Leave some space so that all of the dialog, including the grip used to
  // resize, is visible also when a part of the display is covered.
  if (kOwnTitleRow) available.y = available.y * 85 / 100;
  FitTo(available);
  Centre();
}

void VdrPrefsDialog::FitTo(const wxSize& available) {
  wxScrolledWindow* const tabs[] = {m_recording_tab, m_replay_tab};

  // A scrolled window does not request space for its contents, do it here.
  wxSize tab_size;
  for (auto* tab : tabs) tab_size.IncTo(tab->GetSizer()->CalcMin());
  auto apply = [&] {
    for (auto* tab : tabs) {
      tab->SetMinSize(tab_size);
      tab->InvalidateBestSize();
    }
    SetMinSize(wxDefaultSize);
    GetSizer()->SetSizeHints(this);
  };
  apply();

  const wxSize excess = GetSize() - available;
  if (excess.x > 0 || excess.y > 0) {
    tab_size.x = std::max(tab_size.x - std::max(excess.x, 0), 1);
    tab_size.y = std::max(tab_size.y - std::max(excess.y, 0), 1);
    apply();
  }

  // Let user make the dialog smaller than this, the tabs can scroll.
  wxSize min_size(40 * GetCharWidth(), 15 * GetCharHeight());
  min_size.DecTo(GetSize());
  SetMinSize(min_size);
}

void VdrPrefsDialog::SetTouchSizes(wxWindow* window, int height) {
  for (wxWindow* child : window->GetChildren()) {
    if (dynamic_cast<TitleRow*>(child)) continue;
    if (dynamic_cast<wxCheckBox*>(child) ||
        dynamic_cast<wxRadioButton*>(child)) {
      child->InvalidateBestSize();
      child->SetMinSize(
          wxSize(child->GetMinSize().x, GetIndicatorSize(this) + 2));
    } else if (dynamic_cast<wxButton*>(child) ||
               dynamic_cast<wxSpinCtrl*>(child) ||
               dynamic_cast<wxSpinCtrlDouble*>(child)) {
      child->InvalidateBestSize();
      child->SetMinSize(wxSize(child->GetMinSize().x, height));
    } else {
      SetTouchSizes(child, height);
    }
  }
}

void VdrPrefsDialog::OnProtocolCheck(wxCommandEvent& event) {
  UpdateControlStates();
}

void VdrPrefsDialog::UpdateControlStates() {
  // File rotation controls
  m_log_rotate_interval_ctrl->Enable(m_log_rotate_check->GetValue());

  // Auto-recording controls
  bool auto_record_enabled = m_auto_start_recording_check_->GetValue();
  m_use_speed_threshold_check->Enable(auto_record_enabled);

  // Speed threshold controls - only enabled if both auto-record and use-speed
  // are checked
  bool speed_enabled =
      auto_record_enabled && m_use_speed_threshold_check->GetValue();
  m_speed_threshold_ctrl->Enable(speed_enabled);
  m_stop_delay_ctrl->Enable(speed_enabled);
}

void VdrPrefsDialog::CreateControls() {
  auto* main_sizer = new wxBoxSizer(wxVERTICAL);
  SetSizer(main_sizer);

  const WindowFrame frame = DialogFrame(this);
  if (kOwnTitleRow)
    main_sizer->Add(new TitleRow(this, GetTitle(), frame), 0, wxEXPAND);

  // Create notebook for tabs
  wxNotebook* notebook;
  notebook = new wxNotebook(this, wxID_ANY);
  main_sizer->Add(notebook, 1, wxEXPAND | wxALL, 5);

  // Add tabs
  m_recording_tab = CreateRecordingTab(notebook);
  m_replay_tab = CreateReplayTab(notebook);

  notebook->AddPage(m_recording_tab, _("Recording"));
  notebook->AddPage(m_replay_tab, _("Replay"));

  // Standard dialog buttons
  auto* button_sizer = new wxStdDialogButtonSizer();
  auto ok_button = new wxButton(this, wxID_OK);
  ok_button->Bind(wxEVT_COMMAND_BUTTON_CLICKED,
                  [&](wxCommandEvent& ev) { OnOK(ev); });
  button_sizer->AddButton(ok_button);
  button_sizer->AddButton(new wxButton(this, wxID_CANCEL));
  button_sizer->Realize();
  if (kOwnTitleRow) {
    const int size = GetIconSize(this);
    auto* bottom_sizer = new wxBoxSizer(wxHORIZONTAL);
    bottom_sizer->Add(button_sizer, 1, wxALIGN_CENTER_VERTICAL);
    bottom_sizer->Add(new ResizeGrip(this, wxSize(6 * size, 5 * size), frame));
    main_sizer->Add(bottom_sizer, 0, wxEXPAND);
  } else {
    main_sizer->Add(button_sizer, 0, wxEXPAND | wxALL, 5);
  }

  // Set initial control states
  UpdateControlStates();
}

wxScrolledWindow* VdrPrefsDialog::CreateRecordingTab(wxWindow* parent) {
  auto* panel = new wxScrolledWindow(parent);
  panel->SetScrollRate(5, 5);
  auto* main_sizer = new wxBoxSizer(wxVERTICAL);

  // Protocol selection section
  auto* protocol_box =
      new wxStaticBox(panel, wxID_ANY, _("Recording Protocols"));
  auto* protocol_sizer = new wxStaticBoxSizer(protocol_box, kPairLayout);

  m_nmea0183_check = new wxCheckBox(panel, wxID_ANY, _("NMEA 0183"));
  m_nmea0183_check->SetValue(m_protocols.nmea0183);
  m_nmea0183_check->Bind(wxEVT_CHECKBOX,
                         [&](wxCommandEvent ev) { OnProtocolCheck(ev); });

  protocol_sizer->Add(m_nmea0183_check, 0, wxALL, kBorder);

  m_nmea2000_check = new wxCheckBox(panel, wxID_ANY, _("NMEA 2000"));
  m_nmea2000_check->SetValue(m_protocols.nmea2000);
  m_nmea2000_check->Bind(wxEVT_CHECKBOX,
                         [&](wxCommandEvent ev) { OnProtocolCheck(ev); });
  protocol_sizer->Add(m_nmea2000_check, 0, wxALL, kBorder);

#if 0
  m_signalKCheck = new wxCheckBox(panel, kSignalkCheckId, _("Signal K"));
  m_signalKCheck->SetValue(m_protocols.signalK);
  protocol_sizer->Add(m_signalKCheck, 0, wxALL, kBorder);
#endif

  // On Android, these two boxes are placed side by side.
  auto* top_sizer = new wxBoxSizer(kPairLayout);
  top_sizer->Add(protocol_sizer, 0, wxEXPAND | wxALL, kBorder);

  // Add format choice
  auto* format_box = new wxStaticBox(panel, wxID_ANY, _("Recording Format"));
  auto* format_sizer = new wxStaticBoxSizer(format_box, kPairLayout);

  m_nmea_radio =
      new wxRadioButton(panel, wxID_ANY, _("Raw NMEA"), wxDefaultPosition,
                        wxDefaultSize, wxRB_GROUP);
  m_csv_radio = new wxRadioButton(panel, wxID_ANY, _("CSV with timestamps"));

  format_sizer->Add(m_nmea_radio, 0, wxALL, kBorder);
  format_sizer->Add(m_csv_radio, 0, wxALL, kBorder);

  top_sizer->Add(format_sizer, kOwnTitleRow ? 1 : 0, wxEXPAND | wxALL, kBorder);
  main_sizer->Add(top_sizer, 0, wxEXPAND);

  // Add recording directory controls
  auto* dir_box = new wxStaticBox(panel, wxID_ANY, _("Recording Directory"));
  auto* dir_sizer = new wxStaticBoxSizer(dir_box, wxHORIZONTAL);

  m_dir_ctrl = new wxTextCtrl(panel, wxID_ANY, m_recording_dir,
                              wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
  m_dir_button = new wxButton(panel, wxID_ANY, _("Browse..."));
  m_dir_button->Bind(wxEVT_COMMAND_BUTTON_CLICKED,
                     [&](wxCommandEvent& ev) { OnDirSelect(ev); });

  dir_sizer->Add(m_dir_ctrl, 1, wxALL | wxEXPAND, 5);
  dir_sizer->Add(m_dir_button, 0, wxALL | wxEXPAND, 5);

  main_sizer->Add(dir_sizer, 0, wxEXPAND | wxALL, kBorder);

  // Select current format
  switch (m_format) {
    case VdrDataFormat::kCsv:
      m_csv_radio->SetValue(true);
      break;
    case VdrDataFormat::kRawNmea:
    default:
      m_nmea_radio->SetValue(true);
      break;
  }

  // File management section.
  auto* log_box = new wxStaticBox(panel, wxID_ANY, _("VDR File Management"));
  auto* log_sizer = new wxStaticBoxSizer(log_box, kPairLayout);

  m_log_rotate_check =
      new wxCheckBox(panel, wxID_ANY, _("Create new VDR file every:"));
  m_log_rotate_check->SetValue(m_log_rotate);
  m_log_rotate_check->Bind(wxEVT_CHECKBOX,
                           [&](wxCommandEvent ev) { OnLogRotateCheck(ev); });

  auto* interval_sizer = new wxBoxSizer(wxHORIZONTAL);
  m_log_rotate_interval_ctrl =
      new wxSpinCtrl(panel, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                     wxSP_ARROW_KEYS, 1, 168, m_log_rotate_interval);
  interval_sizer->Add(m_log_rotate_interval_ctrl, 0,
                      wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);
  interval_sizer->Add(new wxStaticText(panel, wxID_ANY, _("hours")), 0,
                      wxALIGN_CENTER_VERTICAL);

  log_sizer->Add(m_log_rotate_check, 0, wxALL, kBorder);
  log_sizer->Add(interval_sizer, 0, wxLEFT | wxRIGHT | wxBOTTOM, kBorder);

  main_sizer->Add(log_sizer, 0, wxEXPAND | wxALL, kBorder);

  // Auto-recording section
  auto* auto_box = new wxStaticBox(panel, wxID_ANY, _("Automatic Recording"));
  auto* auto_sizer = new wxStaticBoxSizer(auto_box, wxVERTICAL);

  // Auto-start option
  m_auto_start_recording_check_ =
      new wxCheckBox(panel, wxID_ANY, _("Automatically start recording"));
  m_auto_start_recording_check_->SetValue(m_auto_start_recording);
  m_auto_start_recording_check_->Bind(
      wxEVT_CHECKBOX, [&](wxCommandEvent ev) { OnAutoRecordCheck(ev); });

  auto_sizer->Add(m_auto_start_recording_check_, 0, wxALL, kBorder);

  // Speed threshold option
  auto* speed_sizer = new wxBoxSizer(wxHORIZONTAL);
  m_use_speed_threshold_check =
      new wxCheckBox(panel, wxID_ANY, _("When speed over ground exceeds"));
  m_use_speed_threshold_check->SetValue(m_use_speed_threshold);
  m_use_speed_threshold_check->Bind(
      wxEVT_CHECKBOX, [&](wxCommandEvent ev) { OnUseSpeedThresholdCheck(ev); });

  speed_sizer->Add(m_use_speed_threshold_check, 0, wxALIGN_CENTER_VERTICAL);

  m_speed_threshold_ctrl = new wxSpinCtrlDouble(
      panel, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
      0.0, 20.0, m_speed_threshold, 0.1);
  speed_sizer->Add(m_speed_threshold_ctrl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT,
                   5);
  speed_sizer->Add(new wxStaticText(panel, wxID_ANY, _("knots")), 0,
                   wxALIGN_CENTER_VERTICAL);
  auto_sizer->Add(speed_sizer, 0, wxLEFT | wxRIGHT | wxBOTTOM, kBorder);

  // Pause delay control
  auto* delay_sizer = new wxBoxSizer(wxHORIZONTAL);
  delay_sizer->Add(
      new wxStaticText(panel, wxID_ANY, _("Pause recording after")), 0,
      wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);
  m_stop_delay_ctrl =
      new wxSpinCtrl(panel, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                     wxSP_ARROW_KEYS, 1, 60, m_stop_delay);
  delay_sizer->Add(m_stop_delay_ctrl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);
  delay_sizer->Add(
      new wxStaticText(panel, wxID_ANY, _("minutes below speed threshold")), 0,
      wxALIGN_CENTER_VERTICAL);
  auto_sizer->Add(delay_sizer, 0, wxLEFT | wxRIGHT | wxBOTTOM, kBorder);
  main_sizer->Add(auto_sizer, 0, wxEXPAND | wxALL, kBorder);

  panel->SetSizer(main_sizer);
  return panel;
}

wxScrolledWindow* VdrPrefsDialog::CreateReplayTab(wxWindow* parent) {
  auto* panel = new wxScrolledWindow(parent);
  panel->SetScrollRate(5, 5);
  auto* main_sizer = new wxBoxSizer(wxVERTICAL);

  // Add network panels for each protocol
  // NMEA 0183 replay mode selection
  auto* nmea0183_box = new wxStaticBox(panel, wxID_ANY, _("Replay Method"));
  auto* nmea0183_sizer = new wxStaticBoxSizer(nmea0183_box, wxVERTICAL);

  m_nmea0183_internal_radio = new wxRadioButton(
      panel, kInternalRadioId, _("NMEA 0183 using internal API"),
      wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
  m_nmea0183_network_radio =
      new wxRadioButton(panel, kNetworkRadioId,
                        _("NMEA 0183 using network connection (UDP/TCP)"));
  m_nmea0183_loopback_radio =
      new wxRadioButton(panel, kLoopbackRadioId,
                        _("All messages using loopback driver (experimental)"));

  m_nmea0183_internal_radio->SetValue(m_protocols.replay_mode ==
                                      ReplayMode::kInternalApi);
  m_nmea0183_network_radio->SetValue(m_protocols.replay_mode ==
                                     ReplayMode::kNetwork);
  m_nmea0183_loopback_radio->SetValue(m_protocols.replay_mode ==
                                      ReplayMode::kLoopback);
  m_nmea0183_internal_radio->Bind(wxEVT_RADIOBUTTON, [&](wxCommandEvent& ev) {
    OnNMEA0183ReplayModeChanged(ev);
  });
  m_nmea0183_network_radio->Bind(wxEVT_RADIOBUTTON, [&](wxCommandEvent& ev) {
    OnNMEA0183ReplayModeChanged(ev);
  });
  m_nmea0183_loopback_radio->Bind(wxEVT_RADIOBUTTON, [&](wxCommandEvent& ev) {
    OnNMEA0183ReplayModeChanged(ev);
  });

  nmea0183_sizer->Add(m_nmea0183_internal_radio, 0, wxALL, kBorder);
  nmea0183_sizer->Add(m_nmea0183_network_radio, 0, wxALL, kBorder);
  nmea0183_sizer->Add(m_nmea0183_loopback_radio, 0, wxALL, kBorder);
  main_sizer->Add(nmea0183_sizer, 0, wxEXPAND | wxALL, kBorder);

  // Network settings

  // Add network panels for each protocol
  m_nmea0183_net_panel = new ConnectionSettingsPanel(panel, _("NMEA 0183"),
                                                     m_protocols.nmea0183Net);
  main_sizer->Add(m_nmea0183_net_panel, 0, wxEXPAND | wxALL, kBorder);
  // Enable/disable NMEA 0183 network panel based on replay mode
  m_nmea0183_net_panel->Enable(m_protocols.replay_mode == ReplayMode::kNetwork);
  m_nmea2000_net_panel =
      new ConnectionSettingsPanel(panel, _("NMEA 2000"), m_protocols.n2kNet);
  m_nmea2000_net_panel->Enable(m_protocols.replay_mode !=
                               ReplayMode::kLoopback);
  main_sizer->Add(m_nmea2000_net_panel, 0, wxEXPAND | wxALL, kBorder);

#if 0  // Signal K support disabled for now
  m_signalKNetPanel = new ConnectionSettingsPanel(panel, _("Signal K"),
                                              m_protocols.signalkNet);
  main_sizer->Add(m_signalKNetPanel, 0, wxEXPAND | wxALL, kBorder);
#endif

  panel->SetSizer(main_sizer);

  return panel;
}

void VdrPrefsDialog::OnOK(wxCommandEvent& event) {
  m_format =
      m_csv_radio->GetValue() ? VdrDataFormat::kCsv : VdrDataFormat::kRawNmea;
  m_log_rotate = m_log_rotate_check->GetValue();
  m_log_rotate_interval = m_log_rotate_interval_ctrl->GetValue();
  m_auto_start_recording = m_auto_start_recording_check_->GetValue();
  m_use_speed_threshold = m_use_speed_threshold_check->GetValue();
  m_speed_threshold = m_speed_threshold_ctrl->GetValue();
  m_stop_delay = m_stop_delay_ctrl->GetValue();

  // Protocol settings
  m_protocols.nmea0183 = m_nmea0183_check->GetValue();
  m_protocols.nmea2000 = m_nmea2000_check->GetValue();
#if 0
  m_protocols.signalK = m_signalKCheck->GetValue();
#endif

  // Network settings
  m_protocols.nmea0183Net = m_nmea0183_net_panel->GetSettings();
  m_protocols.n2kNet = m_nmea2000_net_panel->GetSettings();
#if 0
  m_protocols.signalkNet = m_signalKNetPanel->GetSettings();
#endif
  if (m_nmea0183_internal_radio->GetValue())
    m_protocols.replay_mode = ReplayMode::kInternalApi;
  else if (m_nmea0183_loopback_radio->GetValue())
    m_protocols.replay_mode = ReplayMode::kLoopback;
  else
    m_protocols.replay_mode = ReplayMode::kNetwork;

  event.Skip();
}

void VdrPrefsDialog::OnDirSelect(wxCommandEvent& event) {
  wxString dir_spec;
  int response = PlatformDirSelectorDialog(
      this, &dir_spec, _("Choose a directory"), m_recording_dir);

  // On Android the result might be empty although response is OK.
  if (response == wxID_OK && !dir_spec.empty()) {
    m_recording_dir = dir_spec;
    m_dir_ctrl->SetValue(m_recording_dir);
  }
}

void VdrPrefsDialog::OnLogRotateCheck(wxCommandEvent& event) {
  UpdateControlStates();
}

void VdrPrefsDialog::OnAutoRecordCheck(wxCommandEvent& event) {
  UpdateControlStates();
}

void VdrPrefsDialog::OnUseSpeedThresholdCheck(wxCommandEvent& event) {
  UpdateControlStates();
}

void VdrPrefsDialog::OnNMEA0183ReplayModeChanged(wxCommandEvent& event) {
  m_nmea0183_net_panel->Enable(event.GetId() == kNetworkRadioId);
  m_nmea2000_net_panel->Enable(event.GetId() != kLoopbackRadioId);
}

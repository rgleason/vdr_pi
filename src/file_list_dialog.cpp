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

#include "file_list_dialog.h"

#include <algorithm>

#include <wx/button.h>
#include <wx/filename.h>
#include <wx/sizer.h>
#include <wx/stattext.h>

#ifdef __ANDROID__
#include <QAbstractItemView>
#include <QString>
#endif

#include "ocpn_plugin.h"
#include "title_row.h"

const int FileListDialog::kBrowse = wxWindow::NewControlId();

FileListDialog::FileListDialog(wxWindow* parent,
                               const std::vector<PlaybackFile>& files,
                               const wxString& directory)
    : wxDialog(parent, wxID_ANY, _("Select Playback File"), wxDefaultPosition,
               wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_files(files),
      m_list(new wxListBox(this, wxID_ANY)) {
  const wxFont* font = GetOCPNScaledFont_PlugIn(_("Dialog"));
  if (font && font->IsOk()) SetFont(*font);
  const int size = GetIconSize(this);
  const WindowFrame frame = DialogFrame(this);
  auto* sizer = new wxBoxSizer(wxVERTICAL);
  if (kOwnTitleRow)
    sizer->Add(new TitleRow(this, GetTitle(), frame), 0, wxEXPAND);

  for (const PlaybackFile& file : m_files) {
    m_list->Append(wxFileName(file.path).GetFullName() + "   " +
                   wxDateTime(file.modified).Format("%Y-%m-%d %H:%M"));
  }
  if (!m_files.empty()) m_list->SetSelection(0);
  m_list->SetMinSize(wxSize(8 * size, 5 * size));
#ifdef __ANDROID__
  // Rows and a scroll bar which can be used with a finger.
  if (auto* view = qobject_cast<QAbstractItemView*>(m_list->GetHandle())) {
    view->setStyleSheet(QString("QListView::item { height: %1px; } "
                                "QScrollBar:vertical { width: %2px; }")
                            .arg(size * 7 / 10)
                            .arg(size * 6 / 10));
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  }
#endif
  sizer->Add(m_list, 1, wxEXPAND | wxALL, 4);

  auto* help = new wxStaticText(
      this, wxID_ANY,
      _("Copy files to this folder to make them available:") + "\n" + directory,
      wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
  help->Wrap(10 * size);
  sizer->Add(help, 0, wxEXPAND | wxLEFT | wxRIGHT, 4);

  auto* buttons = new wxBoxSizer(wxHORIZONTAL);
  auto* open = new wxButton(this, wxID_OK, _("Open"));
  open->Enable(!m_files.empty());
  auto* browse = new wxButton(this, kBrowse, _("Browse..."));
  auto* cancel = new wxButton(this, wxID_CANCEL);
  for (wxButton* button : {open, browse, cancel}) {
    button->SetMinSize(
        wxSize(button->GetBestSize().x,
               std::max(button->GetBestSize().y, size * 8 / 10)));
    buttons->Add(button, 1, wxALIGN_CENTER_VERTICAL | wxALL, 2);
  }
  open->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { EndModal(wxID_OK); });
  browse->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { EndModal(kBrowse); });
  cancel->Bind(wxEVT_BUTTON,
               [this](wxCommandEvent&) { EndModal(wxID_CANCEL); });
  if (kOwnTitleRow)
    buttons->Add(new ResizeGrip(this, wxSize(6 * size, 5 * size), frame), 0,
                 wxALIGN_BOTTOM);
  sizer->Add(buttons, 0, wxEXPAND);

  SetSizer(sizer);
  sizer->Fit(this);
  const wxSize display = wxGetDisplaySize();
  SetSize(
      FitInDisplay(GetRect(), wxSize(display.x * 9 / 10, display.y * 8 / 10)));
  Centre();
}

wxString FileListDialog::GetPath() const {
  const int index = m_list->GetSelection();
  if (index < 0 || index >= static_cast<int>(m_files.size())) return "";
  return m_files[index].path;
}

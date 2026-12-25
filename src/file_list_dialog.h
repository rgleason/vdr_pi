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

#ifndef VDR_FILE_LIST_DIALOG_H_
#define VDR_FILE_LIST_DIALOG_H_

#include <vector>

#include <wx/wxprec.h>
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include <wx/dialog.h>
#include <wx/listbox.h>

#include "playback_files.h"

/** Select one of the files available for playback. */
class FileListDialog : public wxDialog {
public:
  /** Returned by ShowModal() if user wants to look for files elsewhere. */
  static const int kBrowse;

  /** @param directory Shown to user as the place to copy files to. */
  FileListDialog(wxWindow* parent, const std::vector<PlaybackFile>& files,
                 const wxString& directory);

  /** Return complete path to selected file, empty if there is none. */
  wxString GetPath() const;

private:
  const std::vector<PlaybackFile> m_files;
  wxListBox* m_list;
};

#endif  // VDR_FILE_LIST_DIALOG_H_

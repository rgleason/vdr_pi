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

/**
 * \file
 * Find files which can be played. Used on Android where the file dialogs
 * available to plugins cannot be relied on.
 */

#ifndef VDR_PLAYBACK_FILES_H_
#define VDR_PLAYBACK_FILES_H_

#include <algorithm>
#include <ctime>
#include <vector>

#include <wx/arrstr.h>
#include <wx/dir.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/string.h>

/** Directory to search for files. */
struct PlaybackDir {
  wxString path;
  wxString pattern;  //!< Like "vdr_*", empty for all files
  bool recursive;    //!< Search also in subdirectories
};

struct PlaybackFile {
  wxString path;  //!< Complete path
  time_t modified;
};

/** Return files in dirs, newest first. Skips directories we cannot read. */
inline std::vector<PlaybackFile> FindPlaybackFiles(
    const std::vector<PlaybackDir>& dirs) {
  wxLogNull no_log;
  wxArrayString paths;
  for (const PlaybackDir& dir : dirs) {
    if (dir.path.empty() || !wxDirExists(dir.path)) continue;
    wxDir::GetAllFiles(dir.path, &paths, dir.pattern,
                       wxDIR_FILES | (dir.recursive ? wxDIR_DIRS : 0));
  }
  std::vector<PlaybackFile> files;
  for (const wxString& p : paths) {
    wxFileName name(p);
    name.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
    const wxString path = name.GetFullPath();
    // Directories might overlap
    if (std::any_of(files.begin(), files.end(),
                    [&](const PlaybackFile& f) { return f.path == path; }))
      continue;
    files.push_back({path, wxFileModificationTime(path)});
  }
  std::sort(files.begin(), files.end(),
            [](const PlaybackFile& a, const PlaybackFile& b) {
              if (a.modified != b.modified) return a.modified > b.modified;
              return a.path < b.path;
            });
  return files;
}

#endif  // VDR_PLAYBACK_FILES_H_

/**************************************************************************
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
 *
 * Moves a finished recording from its temporary file to its final locations
 * without ever deleting the only copy. Used on Android, where recordings
 * can't be written directly to shared storage.
 */

#ifndef RECORDING_STORE_H_
#define RECORDING_STORE_H_

#include <functional>

#include <wx/arrstr.h>
#include <wx/filefn.h>
#include <wx/log.h>
#include <wx/string.h>

/** Copy file from first to second argument, return true on success. */
using CopyFileFunc = std::function<bool(const wxString&, const wxString&)>;

/**
 * Return the possible paths for a finished recording, most preferred first.
 *
 * @param dir Configured recording directory.
 * @param default_dir Value of dir when user has not selected any directory.
 * @param documents_dir Used if no directory is selected, and as a second
 *        choice if the selected one turns out to not be writable.
 */
inline wxArrayString GetRecordingTargets(const wxString& dir,
                                         const wxString& default_dir,
                                         const wxString& documents_dir,
                                         const wxString& filename) {
  auto normalize = [](wxString d) {
    while (d.length() > 1 && d.EndsWith("/")) d.RemoveLast();
    return d;
  };
  const wxString selected = normalize(dir);
  const wxString documents = normalize(documents_dir);
  wxArrayString targets;
  if (!selected.empty() && selected != normalize(default_dir) &&
      selected != documents) {
    targets.Add(selected + "/" + filename);
  }
  targets.Add(documents + "/" + filename);
  return targets;
}

/**
 * Copy temp_file to local_copy and to the first of targets which works. Remove
 * temp_file if any copy succeeded.
 *
 * If all copies fail temp_file is instead renamed to fallback, so that it is
 * not overwritten by next recording. If also that fails it is left in place.
 *
 * @return true if at least one copy succeeded.
 */
inline bool StoreRecording(const wxString& temp_file,
                           const wxString& local_copy,
                           const wxArrayString& targets,
                           const wxString& fallback, const CopyFileFunc& copy) {
  auto try_copy = [&](const wxString& dest) {
    bool ok = copy(temp_file, dest);
    if (ok)
      wxLogMessage("VDR: recording saved to %s", dest);
    else
      wxLogWarning("VDR: cannot copy recording to %s", dest);
    return ok;
  };

  bool stored = try_copy(local_copy);
  for (size_t i = 0; i < targets.GetCount(); i++) {
    if (try_copy(targets[i])) {
      stored = true;
      break;
    }
  }
  if (stored) {
    ::wxRemoveFile(temp_file);
  } else if (::wxRenameFile(temp_file, fallback, false)) {
    wxLogError("VDR: cannot copy recording, it is kept as %s", fallback);
  } else {
    wxLogError("VDR: cannot copy recording, it is kept as %s", temp_file);
  }
  return stored;
}

#endif  // RECORDING_STORE_H_

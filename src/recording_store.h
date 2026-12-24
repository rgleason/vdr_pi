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
#include <initializer_list>

#include <wx/filefn.h>
#include <wx/log.h>
#include <wx/string.h>

/** Copy file from first to second argument, return true on success. */
using CopyFileFunc = std::function<bool(const wxString&, const wxString&)>;

/**
 * Copy temp_file to all destinations and remove it if any copy succeeded.
 *
 * If all copies fail temp_file is instead renamed to fallback, so that it is
 * not overwritten by next recording. If also that fails it is left in place.
 *
 * @return true if at least one copy succeeded.
 */
inline bool StoreRecording(const wxString& temp_file,
                           std::initializer_list<wxString> destinations,
                           const wxString& fallback, const CopyFileFunc& copy) {
  bool stored = false;
  for (const auto& dest : destinations) {
    if (copy(temp_file, dest)) {
      wxLogMessage("VDR: recording saved to %s", dest);
      stored = true;
    } else {
      wxLogWarning("VDR: cannot copy recording to %s", dest);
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

/***************************************************************************
 *   Copyright (C) 2011  Jean-Eudes Onfray                                 *
 *   Copyright (C) 2025  Sebastian Rosset                                  *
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

#include <ctime>

#include "wx/wxprec.h"

#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#include "wx/regex.h"
#include "wx/tokenzr.h"

#include "vdr_pi_time.h"

wxString FormatIsoDateTime(const wxDateTime& ts) {
  return ts.Format("%Y-%m-%dT%H:%M:%S.%lZ", wxDateTime::UTC);
}

/** Return days since 1970-01-01, a negative number for dates before that. */
static long long DaysSinceEpoch(int year, int month, int day) {
  // Count years from March so that the leap day comes last.
  if (month <= 2) year -= 1;
  const long long era = (year >= 0 ? year : year - 399) / 400;
  const long long year_of_era = year - era * 400;
  const long long day_of_year =
      (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
  const long long day_of_era =
      year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
  return era * 146097 + day_of_era - 719468;
}

bool TimestampParser::ParseTimeField(const wxString& time_str,
                                     NmeaTimeInfo& info, int& precision) {
  if (time_str.length() < 6) return false;

  // Parse base time components
  info.tm.tm_hour = wxAtoi(time_str.Mid(0, 2));
  info.tm.tm_min = wxAtoi(time_str.Mid(2, 2));
  info.tm.tm_sec = wxAtoi(time_str.Mid(4, 2));

  // Parse optional milliseconds
  info.millisecond = 0;
  precision = 0;                // Default precision
  if (time_str.length() > 7) {  // Has decimal point and subseconds
    // Check if we actually have a decimal point
    if (time_str[6] != '.') return false;

    // Get the subseconds string
    wxString subsec_str = time_str.Mid(7);
    if (subsec_str.empty()) return false;

    // Calculate precision from subseconds length
    precision = subsec_str.length();

    // Convert to milliseconds
    double subseconds = wxAtof("0." + subsec_str);
    info.millisecond = static_cast<int>(subseconds * 1000);
  }

  // Validate time components
  if (info.tm.tm_hour < 0 || info.tm.tm_hour > 23 || info.tm.tm_min < 0 ||
      info.tm.tm_min > 59 || info.tm.tm_sec < 0 || info.tm.tm_sec > 59 ||
      info.millisecond < 0 || info.millisecond >= 1000) {
    return false;
  }

  info.has_time = true;
  return true;
}

bool TimestampParser::ParseRMCDate(const wxString& date_str,
                                   NmeaTimeInfo& info) {
  if (date_str.length() < 6) return false;

  info.tm.tm_mday = wxAtoi(date_str.Mid(0, 2));
  info.tm.tm_mon = wxAtoi(date_str.Mid(2, 2));
  int twoDigitYear = wxAtoi(date_str.Mid(4, 2));
  // Use sliding window: years 00-69 are 2000-2069, years 70-99 are 1970-1999
  info.tm.tm_year =
      ((twoDigitYear >= 70) ? 1900 + twoDigitYear : 2000 + twoDigitYear) - 1900;

  return ValidateAndSetDate(info);
}

bool TimestampParser::ValidateAndSetDate(NmeaTimeInfo& info) {
  if (info.tm.tm_mon < 1 || info.tm.tm_mon > 12 || info.tm.tm_mday < 1 ||
      info.tm.tm_mday > 31 || info.tm.tm_year < 0) {
    return false;
  }

  // Cache valid date components for sentences with only time
  m_last_valid_year = info.tm.tm_year + 1900;
  m_last_valid_month = info.tm.tm_mon;
  m_last_valid_day = info.tm.tm_mday;

  info.has_date = true;
  return true;
}

// Applies cached date if available
void TimestampParser::ApplyCachedDate(NmeaTimeInfo& info) const {
  if (m_last_valid_year > 0) {
    info.tm.tm_year = m_last_valid_year - 1900;
    info.tm.tm_mon = m_last_valid_month;
    info.tm.tm_mday = m_last_valid_day;
    info.has_date = true;
  }
}

bool TimestampParser::ParseIso8601Timestamp(const wxString& time_str,
                                            wxDateTime* timestamp) {
  // Expected format: YYYY-MM-DDThh:mm:ss[.sss] followed by Z or +hh:mm
  //
  // wxDateTime::ParseFormat() is not used since it takes a detour over local
  // time. This fails for the hour which does not exist in local time when
  // daylight saving starts.
  static const wxRegEx kFormat(
      "^([0-9]{4})-([0-9]{2})-([0-9]{2})T([0-9]{2}):([0-9]{2}):([0-9]{2})"
      "(\\.([0-9]{1,3}))?(Z|([+-])([0-9]{2}):?([0-9]{2}))$");
  *timestamp = wxDateTime();
  if (!kFormat.Matches(time_str)) return false;
  auto field = [&](int index) {
    return wxAtoi(kFormat.GetMatch(time_str, index));
  };

  const int year = field(1), month = field(2), day = field(3);
  const int hour = field(4), minute = field(5), second = field(6);
  if (month < 1 || month > 12 || day < 1 ||
      day > wxDateTime::GetNumberOfDays(
                static_cast<wxDateTime::Month>(month - 1), year) ||
      hour > 23 || minute > 59 || second > 59) {
    return false;
  }
  // Pad to three digits, ".5" is 500 milliseconds.
  const int millisecond =
      wxAtoi((kFormat.GetMatch(time_str, 8) + "000").Left(3));
  int offset = 0;  // Seconds east of UTC
  if (kFormat.GetMatch(time_str, 9) != "Z") {
    offset = field(11) * 3600 + field(12) * 60;
    if (kFormat.GetMatch(time_str, 10) == "-") offset = -offset;
  }

  const wxLongLong_t seconds = DaysSinceEpoch(year, month, day) * 86400 +
                               hour * 3600 + minute * 60 + second - offset;
  *timestamp = wxDateTime(wxLongLong(seconds * 1000 + millisecond));
  return true;
}

bool TimestampParser::ParseTimestamp(const wxString& sentence,
                                     wxDateTime& timestamp, int& precision) {
  // Check for valid NMEA sentence
  if (sentence.IsEmpty() || sentence[0] != '$') {
    return false;
  }

  // Split the sentence into fields
  wxStringTokenizer tok(sentence, wxT(",*"));
  if (!tok.HasMoreTokens()) return false;

  wxString sentence_id = tok.GetNextToken();
  wxString talker_id = sentence_id.Mid(1, 2);
  wxString sentence_type = sentence_id.Mid(3);

  if (m_use_only_primary_source &&
      (m_primary_source.talker_id != talker_id ||
       m_primary_source.sentence_id != sentence_type)) {
    return false;
  }
  NmeaTimeInfo time_info;

  // Handle different sentence types
  if (sentence_type == "RMC") {  // GPRMC, GNRMC, etc
    // Example:
    // $GPRMC,092211.00,A,5759.09700,N,01144.34344,E,5.257,28.27,200715,,,A*58
    // Time field
    if (!tok.HasMoreTokens()) return false;
    wxString time_str = tok.GetNextToken();
    if (!ParseTimeField(time_str, time_info, precision)) return false;
    // Skip to date field (field 9)
    for (int i = 0; i < 7 && tok.HasMoreTokens(); i++) {
      tok.GetNextToken();
    }

    // Parse date
    if (!tok.HasMoreTokens()) return false;
    wxString date_str = tok.GetNextToken();
    if (!ParseRMCDate(date_str, time_info)) return false;
  } else if (sentence_type == "ZDA") {  // GPZDA, GNZDA, etc
    // Parse time
    if (!tok.HasMoreTokens()) return false;
    wxString time_str = tok.GetNextToken();
    if (!ParseTimeField(time_str, time_info, precision)) return false;

    // Parse date components
    if (!tok.HasMoreTokens()) return false;
    time_info.tm.tm_mday = wxAtoi(tok.GetNextToken());
    if (!tok.HasMoreTokens()) return false;
    time_info.tm.tm_mon = wxAtoi(tok.GetNextToken());
    if (!tok.HasMoreTokens()) return false;
    // ZDA uses 4-digit year, tm_year is years since 1900.
    time_info.tm.tm_year = wxAtoi(tok.GetNextToken()) - 1900;

    if (!ValidateAndSetDate(time_info)) return false;
  } else if (sentence_type == "GLL") {
    // For GLL, time is in field 5
    for (int i = 0; i < 4 && tok.HasMoreTokens(); i++) {
      tok.GetNextToken();  // Skip lat/lon fields
    }
    if (!tok.HasMoreTokens()) return false;
    wxString timeStr = tok.GetNextToken();
    if (!ParseTimeField(timeStr, time_info, precision)) return false;

    // Try to use cached date information
    ApplyCachedDate(time_info);
  } else if (sentence_type == "GGA" || sentence_type == "GBS") {
    // These sentences have time in field 1
    if (!tok.HasMoreTokens()) return false;
    wxString time_str = tok.GetNextToken();
    if (!ParseTimeField(time_str, time_info, precision)) return false;

    // Try to use cached date information
    ApplyCachedDate(time_info);
  }
  if (m_use_only_primary_source && precision != m_primary_source.precision) {
    return false;
  }

  // Return false if we don't have both date and time
  if (!time_info.IsComplete()) {
    return false;
  }

  wxString isoTime = wxString::Format(
      "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", time_info.tm.tm_year + 1900,
      time_info.tm.tm_mon, time_info.tm.tm_mday, time_info.tm.tm_hour,
      time_info.tm.tm_min, time_info.tm.tm_sec, time_info.millisecond);

  return ParseIso8601Timestamp(isoTime, &timestamp);
}

void TimestampParser::SetPrimaryTimeSource(const wxString& talker_id,
                                           const wxString& msg_type,
                                           int precision) {
  m_primary_source = TimeSource{talker_id, msg_type, precision};
  m_use_only_primary_source = true;
}

void TimestampParser::DisablePrimaryTimeSource() {
  m_use_only_primary_source = false;
}

void TimestampParser::Reset() {
  m_last_valid_year = 0;
  m_last_valid_month = 0;
  m_last_valid_day = 0;
  m_use_only_primary_source = false;
}

bool TimestampParser::ParseCsvLineTimestamp(const wxString& line,
                                            unsigned int timestamp_idx,
                                            unsigned int message_idx,
                                            wxString* message,
                                            wxDateTime* timestamp) {
  wxArrayString fields;
  wxString current_field;
  bool in_quotes = false;

  for (size_t i = 0; i < line.Length(); i++) {
    wxChar ch = line[i];

    if (ch == '"') {
      if (in_quotes && i + 1 < line.Length() && line[i + 1] == '"') {
        // Double quotes inside quoted field = escaped quote
        current_field += '"';
        i++;  // Skip next quote
      } else {
        // Toggle quote state
        in_quotes = !in_quotes;
      }
    } else if (ch == ',' && !in_quotes) {
      // End of field
      fields.Add(current_field);
      current_field.Clear();
    } else {
      current_field += ch;
    }
  }

  // Add the last field
  fields.Add(current_field);

  // Parse timestamp if requested and available
  if (timestamp && timestamp_idx != static_cast<unsigned int>(-1) &&
      timestamp_idx < fields.GetCount()) {
    if (!ParseIso8601Timestamp(fields[timestamp_idx], timestamp)) {
      return false;
    }
  }

  // Get message field
  if (message_idx == static_cast<unsigned int>(-1) ||
      message_idx >= fields.GetCount()) {
    return false;
  }

  // No need to unescape quotes here as we handled them during parsing
  *message = fields[message_idx];
  return true;
}

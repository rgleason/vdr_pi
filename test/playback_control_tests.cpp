#include <gtest/gtest.h>

#include <wx/app.h>
#include <wx/ffile.h>
#include <wx/filefn.h>
#include <wx/filename.h>

#include "control_gui.h"
#include "mock_plugin_api.h"
#include "record_play_mgr.h"
#include "vdr_pi.h"

/** Test start, pause, seek and restart using generated files. */
class PlaybackControlTests : public ::testing::Test {
protected:
  void SetUp() override {
    wxLog::SetLogLevel(wxLOG_Error);
    m_path = wxFileName::CreateTempFileName("vdr_play");
    m_mgr.Init();
  }
  void TearDown() override {
    m_mgr.DeInit();
    wxRemoveFile(m_path);
    ClearNMEASentences();
  }

  /** Load file with one line for each index 0..count - 1. */
  template <class T>
  void Load(int count, T get_line, const wxString& header = "") {
    wxString s(header);
    for (int i = 0; i < count; i++) s += get_line(i) + "\n";
    wxFFile(m_path, "wb").Write(s);
    bool has_timestamps;
    wxString error;
    ASSERT_TRUE(m_mgr.LoadFile(m_path));
    ASSERT_TRUE(m_mgr.ScanFileTimestamps(has_timestamps, error)) << error;
    ClearNMEASentences();
  }

  /** Sentence number i, one per minute from midnight. */
  static wxString Timed(int i) {
    return AddChecksum(
        wxString::Format("$GPRMC,%02d%02d00,A,4807.038,N,01131.000,E,%d.0,"
                         "084.4,230394,003.1,W",
                         i / 60, i % 60, i));
  }
  static wxString Untimed(int i) {
    return AddChecksum(wxString::Format("$GPHDT,%d.0,T", i));
  }
  static wxString Csv(int i) {
    return wxString::Format("2026-01-02T%02d:%02d:00.000Z,NMEA0183,HDT,\"%s\"",
                            i / 60, i % 60, Untimed(i));
  }

  static wxString AddChecksum(const wxString& s) {
    int sum = 0;
    for (size_t i = 1; i < s.length(); i++) sum ^= static_cast<int>(s[i]);
    return s + wxString::Format("*%02X", sum);
  }

  /** Play and return what is sent before the timer needs to fire. */
  std::vector<wxString> Play() {
    ClearNMEASentences();
    wxString status;
    m_mgr.StartPlayback(status);
    return GetNMEASentences();
  }

  void PlayToEnd() {
    for (int i = 0; i < 1000 && !m_mgr.IsAtFileEnd(); i++) m_mgr.Notify();
    ASSERT_TRUE(m_mgr.IsAtFileEnd());
    ASSERT_FALSE(m_mgr.IsPlaying());
  }

  wxAppConsole m_app;
  VdrPi m_plugin{nullptr};
  MockControlGui m_gui;
  RecordPlayMgr m_mgr{&m_plugin, &m_gui};
  wxString m_path;
};

TEST_F(PlaybackControlTests, ContinuesAfterPauseWithoutTimestamps) {
  Load(50, Untimed);
  EXPECT_EQ(Play().at(0), Untimed(0));
  m_mgr.PausePlayback();
  EXPECT_EQ(Play().at(0), Untimed(10));
}

TEST_F(PlaybackControlTests, ContinuesAfterPauseWithTimestamps) {
  Load(60, Timed);
  // The first two are read: the second is not due but is sent anyway.
  EXPECT_EQ(Play().size(), 2u);
  m_mgr.PausePlayback();
  EXPECT_EQ(Play().at(0), Timed(2));
}

TEST_F(PlaybackControlTests, RestartsAtEndWithTimestamps) {
  Load(60, Timed);
  Play();
  ASSERT_TRUE(m_mgr.SeekToFraction(1.0));
  PlayToEnd();
  const auto sentences = Play();
  EXPECT_EQ(sentences.size(), 2u);
  EXPECT_EQ(sentences.at(0), Timed(0));
  EXPECT_TRUE(m_mgr.IsPlaying());
  EXPECT_FALSE(m_mgr.IsAtFileEnd());
}

TEST_F(PlaybackControlTests, RestartsAtEndWithoutTimestamps) {
  Load(25, Untimed);
  Play();
  PlayToEnd();
  // Also the last ones, less than a complete batch, should be sent.
  EXPECT_EQ(GetNMEASentences().size(), 25u);
  EXPECT_EQ(Play().at(0), Untimed(0));
}

TEST_F(PlaybackControlTests, RestartsAtEndCsv) {
  Load(60, Csv, "timestamp,type,id,message\n");
  Play();
  ASSERT_TRUE(m_mgr.SeekToFraction(1.0));
  PlayToEnd();
  const auto sentences = Play();
  EXPECT_EQ(sentences.size(), 2u);
  EXPECT_EQ(sentences.at(0), Untimed(0));
}

TEST_F(PlaybackControlTests, PlaysFromSelectedPosition) {
  Load(61, Timed);
  ASSERT_TRUE(m_mgr.SeekToFraction(0.5));
  EXPECT_EQ(Play().at(0), Timed(31));
  m_mgr.PausePlayback();

  Load(61, Csv, "timestamp,type,id,message\n");
  ASSERT_TRUE(m_mgr.SeekToFraction(0.5));
  EXPECT_EQ(Play().at(0), Untimed(31));
  m_mgr.PausePlayback();

  Load(50, Untimed);
  ASSERT_TRUE(m_mgr.SeekToFraction(0.5));
  EXPECT_EQ(Play().at(0), Untimed(26));
}

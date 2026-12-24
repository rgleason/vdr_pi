#include <gtest/gtest.h>

#include <wx/ffile.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/log.h>

#include "recording_store.h"

class RecordingStoreTests : public ::testing::Test {
protected:
  void SetUp() override {
    m_dir = wxFileName::CreateTempFileName("vdr_store");
    wxRemoveFile(m_dir);
    ASSERT_TRUE(wxFileName::Mkdir(m_dir));
    m_temp = m_dir + "/vdr_temp.txt";
    m_fallback = m_dir + "/vdr_1.txt";
    wxFFile f(m_temp, "w");
    f.Write("data");
  }
  void TearDown() override {
    wxFileName::Rmdir(m_dir, wxPATH_RMDIR_RECURSIVE);
  }

  static bool Copy(const wxString& from, const wxString& to) {
    return !to.Contains("bad") && wxCopyFile(from, to);
  }

  wxLogNull m_no_log;
  wxString m_dir, m_temp, m_fallback;
};

TEST_F(RecordingStoreTests, RemovesTempWhenCopied) {
  EXPECT_TRUE(StoreRecording(m_temp, {m_dir + "/a", m_dir + "/b"}, m_fallback,
                             Copy));
  EXPECT_TRUE(wxFileExists(m_dir + "/a"));
  EXPECT_TRUE(wxFileExists(m_dir + "/b"));
  EXPECT_FALSE(wxFileExists(m_temp));
  EXPECT_FALSE(wxFileExists(m_fallback));
}

TEST_F(RecordingStoreTests, OneCopyIsEnough) {
  EXPECT_TRUE(StoreRecording(m_temp, {m_dir + "/a", m_dir + "/bad"},
                             m_fallback, Copy));
  EXPECT_TRUE(wxFileExists(m_dir + "/a"));
  EXPECT_FALSE(wxFileExists(m_temp));
}

TEST_F(RecordingStoreTests, KeepsDataWhenAllCopiesFail) {
  EXPECT_FALSE(StoreRecording(m_temp, {m_dir + "/bad1", m_dir + "/bad2"},
                              m_fallback, Copy));
  EXPECT_FALSE(wxFileExists(m_temp));
  EXPECT_EQ(wxFileName::GetSize(m_fallback), 4);
}

TEST_F(RecordingStoreTests, KeepsTempWhenFallbackExists) {
  wxCopyFile(m_temp, m_fallback);
  EXPECT_FALSE(StoreRecording(m_temp, {m_dir + "/bad"}, m_fallback, Copy));
  EXPECT_TRUE(wxFileExists(m_temp));
}

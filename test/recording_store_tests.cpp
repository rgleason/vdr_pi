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
  wxArrayString targets;
  targets.Add(m_dir + "/b");
  targets.Add(m_dir + "/c");
  EXPECT_TRUE(StoreRecording(m_temp, m_dir + "/a", targets, m_fallback, Copy));
  EXPECT_TRUE(wxFileExists(m_dir + "/a"));
  EXPECT_TRUE(wxFileExists(m_dir + "/b"));
  EXPECT_FALSE(wxFileExists(m_dir + "/c"));  // Only first working one is used
  EXPECT_FALSE(wxFileExists(m_temp));
  EXPECT_FALSE(wxFileExists(m_fallback));
}

TEST_F(RecordingStoreTests, UsesSecondTargetWhenFirstFails) {
  wxArrayString targets;
  targets.Add(m_dir + "/bad");
  targets.Add(m_dir + "/c");
  EXPECT_TRUE(StoreRecording(m_temp, m_dir + "/a", targets, m_fallback, Copy));
  EXPECT_TRUE(wxFileExists(m_dir + "/c"));
  EXPECT_FALSE(wxFileExists(m_temp));
}

TEST_F(RecordingStoreTests, OneCopyIsEnough) {
  wxArrayString targets;
  targets.Add(m_dir + "/bad");
  EXPECT_TRUE(StoreRecording(m_temp, m_dir + "/a", targets, m_fallback, Copy));
  EXPECT_TRUE(wxFileExists(m_dir + "/a"));
  EXPECT_FALSE(wxFileExists(m_temp));
}

TEST_F(RecordingStoreTests, KeepsDataWhenAllCopiesFail) {
  wxArrayString targets;
  targets.Add(m_dir + "/bad2");
  EXPECT_FALSE(
      StoreRecording(m_temp, m_dir + "/bad1", targets, m_fallback, Copy));
  EXPECT_FALSE(wxFileExists(m_temp));
  EXPECT_EQ(wxFileName::GetSize(m_fallback), 4);
}

TEST_F(RecordingStoreTests, KeepsTempWhenFallbackExists) {
  wxCopyFile(m_temp, m_fallback);
  EXPECT_FALSE(StoreRecording(m_temp, m_dir + "/bad", wxArrayString(),
                              m_fallback, Copy));
  EXPECT_TRUE(wxFileExists(m_temp));
}

TEST(RecordingTargetsTests, UsesDocumentsWhenNothingSelected) {
  for (const char* dir : {"", "/default", "/default/", "/docs"}) {
    auto targets = GetRecordingTargets(dir, "/default", "/docs", "f.txt");
    ASSERT_EQ(targets.GetCount(), 1u) << dir;
    EXPECT_EQ(targets[0], "/docs/f.txt");
  }
}

TEST(RecordingTargetsTests, PrefersSelectedDirectory) {
  auto targets = GetRecordingTargets("/my dir/", "/default", "/docs", "f.txt");
  ASSERT_EQ(targets.GetCount(), 2u);
  EXPECT_EQ(targets[0], "/my dir/f.txt");
  EXPECT_EQ(targets[1], "/docs/f.txt");
}

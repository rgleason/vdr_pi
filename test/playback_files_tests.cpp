#include <gtest/gtest.h>

#include <wx/ffile.h>
#include <wx/filefn.h>
#include <wx/filename.h>

#include "playback_files.h"

class PlaybackFilesTests : public ::testing::Test {
protected:
  void SetUp() override {
    m_dir = wxFileName::CreateTempFileName("vdr_files");
    wxRemoveFile(m_dir);
    ASSERT_TRUE(wxFileName::Mkdir(m_dir + "/VDR/sub", wxS_DIR_DEFAULT,
                                  wxPATH_MKDIR_FULL));
  }
  void TearDown() override { wxFileName::Rmdir(m_dir, wxPATH_RMDIR_RECURSIVE); }

  /** Create file last modified given number of minutes ago. */
  void Create(const wxString& name, int age) {
    const wxString path = m_dir + "/" + name;
    wxFFile(path, "w").Write("data");
    const wxDateTime t = wxDateTime::Now() - wxTimeSpan::Minutes(age);
    ASSERT_TRUE(wxFileName(path).SetTimes(nullptr, &t, nullptr));
  }

  static wxString Names(const std::vector<PlaybackDir>& dirs) {
    wxString s;
    for (auto& f : FindPlaybackFiles(dirs))
      s += wxFileName(f.path).GetFullName() + " ";
    return s;
  }

  wxString m_dir;
};

TEST_F(PlaybackFilesTests, NewestFirstAlsoInSubdirectories) {
  Create("VDR/old.txt", 30);
  Create("VDR/sub/new.nmea", 10);
  Create("VDR/no_extension", 20);
  EXPECT_EQ(Names({{m_dir + "/VDR", "", true}}),
            "new.nmea no_extension old.txt ");
  EXPECT_EQ(Names({{m_dir + "/VDR", "", false}}), "no_extension old.txt ");
}

TEST_F(PlaybackFilesTests, UsesPattern) {
  Create("vdr_1.txt", 10);
  Create("opencpn.log", 20);
  EXPECT_EQ(Names({{m_dir, "vdr_*", false}}), "vdr_1.txt ");
}

TEST_F(PlaybackFilesTests, ListsFileOnceIfDirectoriesOverlap) {
  Create("VDR/a.txt", 10);
  EXPECT_EQ(Names({{m_dir + "/VDR", "", true},
                   {m_dir + "/VDR/", "*.txt", false},
                   {m_dir + "/VDR/sub/..", "*.txt", false}}),
            "a.txt ");
}

TEST_F(PlaybackFilesTests, IgnoresMissingDirectories) {
  EXPECT_EQ(Names({{"", "", true}, {m_dir + "/missing", "", true}}), "");
}

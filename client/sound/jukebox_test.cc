#include "client/sound/jukebox.h"

#include <cstddef>
#include <cstdint>
#include <set>

#include "gtest/gtest.h"

namespace {

using Cue = nanommo::Jukebox::Cue;

}  // namespace

TEST(Jukebox, FadesInRestsBetweenPlaysAndFadesOut) {
  nanommo::Jukebox jukebox;
  EXPECT_EQ(jukebox.Update(0.0f, true, false), Cue::kStart);
  jukebox.Update(1.5f, true, true);
  EXPECT_FLOAT_EQ(jukebox.volume(), 0.5f);
  jukebox.Update(10.0f, true, true);
  EXPECT_FLOAT_EQ(jukebox.volume(), 1.0f);

  // The track ends, and the music rests before it plays again.
  EXPECT_EQ(jukebox.Update(1.0f, true, false), Cue::kNothing);
  EXPECT_EQ(jukebox.Update(nanommo::Jukebox::kRest - 2.0f, true, false),
            Cue::kNothing);
  EXPECT_EQ(jukebox.Update(1.0f, true, false), Cue::kStart);

  // Leaving the world fades it out, and then stops it.
  jukebox.Update(10.0f, true, true);
  EXPECT_EQ(jukebox.Update(0.75f, false, true), Cue::kNothing);
  EXPECT_FLOAT_EQ(jukebox.volume(), 0.5f);
  EXPECT_EQ(jukebox.Update(0.75f, false, true), Cue::kStop);
}

TEST(Playlist, PlaysEachSongOnceARoundAndNoneTwiceInARow) {
  for (uint32_t seed = 0; seed < 50; ++seed) {
    nanommo::Playlist playlist(5, seed);
    size_t last = 5;
    for (int round = 0; round < 4; ++round) {
      std::set<size_t> heard;
      for (int i = 0; i < 5; ++i) {
        const size_t song = playlist.Next();
        EXPECT_NE(song, last);
        heard.insert(song);
        last = song;
      }
      EXPECT_EQ(heard, (std::set<size_t>{0, 1, 2, 3, 4}));
    }
  }
}

TEST(Playlist, PlaysAnOnlySongAgain) {
  nanommo::Playlist playlist(1, 7);
  EXPECT_EQ(playlist.Next(), 0u);
  EXPECT_EQ(playlist.Next(), 0u);
}

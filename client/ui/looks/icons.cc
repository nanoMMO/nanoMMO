#include "client/ui/looks/icons.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include "absl/base/no_destructor.h"

#include "client/ui/looks/hand.h"

namespace nanommo::looks {

namespace {

using Kind = Mark::Kind;

struct Line {
  Kind kind;
  const char* path;
  float width = 0.0f;
  /// Number of copies around the center, starting at from degrees.
  int times = 1;
  float from = 0.0f;
};

struct Named {
  const char* name;
  std::vector<Line> lines;
};

constexpr Kind kBody = Kind::kBody;
constexpr Kind kOther = Kind::kOther;
constexpr Kind kOver = Kind::kOver;
constexpr Kind kOtherOver = Kind::kOtherOver;
constexpr Kind kLine = Kind::kLine;
constexpr Kind kFlick = Kind::kFlick;
constexpr Kind kHole = Kind::kHole;
constexpr Kind kScore = Kind::kScore;
constexpr Kind kNick = Kind::kNick;
constexpr Kind kRing = Kind::kRing;

const std::vector<Named>& Drawings() {
  static const absl::NoDestructor<std::vector<Named>> drawings({
      // Skills.
      {"strike",
       {{kOther, "M 47 95 C 80 90 97 66 93 36 C 105 66 92 103 47 95 Z"},
        {kOther, "M 5 50 C 6 26 24 8 50 5 C 30 14 16 28 14 48 Z"},
        {kBody, "M 35 59 L 76 14 L 91 7 L 87 23 L 43 67 Z"},
        {kNick, "M 43 61 L 82 17", 3.5f},
        {kOver, "M 23 49 C 34 53 47 66 52 78 L 44 83 C 40 72 30 62 18 57 Z"},
        {kLine, "M 32 70 L 17 85", 9.0f},
        {kBody,
         "M 13 80 C 19 80 22 85 20 90 C 18 96 9 97 6 92 C 3 86 7 80 "
         "13 80 Z"}}},
      {"thrust",
       {{kFlick, "M 6 60 L 40 26", 5.0f},
        {kFlick, "M 4 40 L 22 22", 4.0f},
        {kFlick, "M 42 96 L 76 62", 5.0f},
        {kFlick, "M 62 97 L 80 79", 4.0f},
        {kLine, "M 58 44 L 12 90", 8.5f},
        {kBody,
         "M 95 6 C 76 9 57 20 50 35 C 49 43 57 51 65 50 C 80 43 91 25 "
         "95 6 Z"},
        {kNick, "M 57 44 L 87 14", 4.0f},
        {kScore, "M 41 50 L 51 60", 3.5f},
        {kScore, "M 34 57 L 44 67", 3.5f}}},
      {"kick",
       {{kBody,
         "M 16 8 L 44 4 L 47 40 C 52 50 68 53 79 60 C 88 66 88 77 82 80 "
         "L 20 83 C 14 70 21 52 18 40 Z"},
        {kBody, "M 18 88 L 84 85 L 82 94 L 20 96 Z"},
        {kScore, "M 16 20 L 46 15", 4.5f},
        {kScore, "M 33 38 L 49 33", 3.5f},
        {kScore, "M 36 49 L 53 43", 3.5f},
        {kNick, "M 26 76 C 40 74 56 76 76 73", 3.0f},
        {kFlick, "M 89 54 L 98 33", 5.5f},
        {kFlick, "M 74 46 L 77 20", 5.5f},
        {kFlick, "M 60 40 L 60 24", 4.5f},
        {kFlick, "M 91 72 L 99 66", 4.0f}}},
      {"second wind",
       {{kBody,
         "M 51 93 C 30 78 7 58 9 34 C 11 13 37 8 50 29 C 62 9 90 13 91 "
         "35 C 92 58 71 77 51 93 Z"},
        {kScore, "M 18 42 C 30 28 44 52 58 42 C 66 35 72 26 82 32", 6.0f},
        {kScore, "M 25 58 C 36 48 48 66 60 57 C 66 52 72 48 80 50", 5.0f},
        {kScore, "M 38 72 C 45 66 52 76 62 68", 4.0f}}},
      {"whirlwind",
       {{kBody, "M 6 17 C 26 3 76 2 95 15 C 78 28 28 30 6 17 Z"},
        {kHole, "M 23 15 C 38 9 64 9 78 14 C 62 19 38 20 23 15 Z"},
        {kBody,
         "M 15 31 C 40 40 72 38 90 25 C 88 39 60 49 34 46 C 24 44 17 39 "
         "15 31 Z"},
        {kBody,
         "M 29 53 C 48 56 68 52 80 43 C 77 57 62 65 45 62 C 37 60 31 58 "
         "29 53 Z"},
        {kBody,
         "M 38 69 C 50 72 61 68 68 61 C 67 73 58 79 47 77 C 42 76 39 73 "
         "38 69 Z"},
        {kBody,
         "M 43 83 C 51 85 56 81 60 77 C 60 89 51 97 37 98 C 44 93 46 89 "
         "43 83 Z"},
        {kFlick, "M 8 42 L 20 58", 4.0f},
        {kFlick, "M 94 40 L 84 60", 4.0f}}},
      {"earthsplitter",
       {{kBody, "M 3 65 L 20 54 L 39 59 L 46 97 L 6 95 Z"},
        {kBody, "M 97 61 L 81 51 L 62 58 L 54 97 L 95 93 Z"},
        {kBody, "M 51 3 L 63 30 L 58 54 L 50 90 L 42 54 L 37 32 Z"},
        {kNick, "M 51 14 L 51 66", 4.5f},
        {kBody, "M 20 19 L 31 26 L 26 40 L 13 33 Z"},
        {kBody, "M 78 13 L 88 26 L 75 36 L 69 24 Z"},
        {kScore, "M 11 73 L 37 69", 3.5f},
        {kScore, "M 15 84 L 40 81", 3.5f},
        {kScore, "M 64 70 L 90 71", 3.5f},
        {kScore, "M 61 82 L 86 82", 3.5f}}},
      {"frost nova",
       {{kBody, "M 50 45 L 41 27 L 50 1 L 59 27 Z", 0.0f, 6, 0.0f},
        {kBody, "M 50 42 L 46 32 L 50 20 L 54 32 Z", 0.0f, 6, 30.0f},
        {kNick, "M 50 8 L 50 38", 3.4f, 6, 0.0f},
        {kFlick, "M 50 14 L 50 5", 3.5f, 6, 30.0f}}},
      {"searing arc",
       {{kOther,
         "M 11 84 C 44 92 78 74 85 40 C 87 29 84 18 79 8 C 94 19 101 "
         "38 94 58 C 84 88 46 104 11 84 Z"},
        {kBody,
         "M 27 78 C 14 60 30 52 27 30 C 41 40 42 52 46 55 C 54 46 52 26 "
         "46 12 C 66 26 77 48 68 64 C 60 79 41 86 27 78 Z"},
        {kNick, "M 39 78 C 51 74 58 62 55 44", 5.5f},
        {kNick, "M 32 70 C 34 64 36 60 35 52", 4.0f}}},
      {"stormcaller",
       {{kBody,
         "M 16 46 C 2 44 2 27 17 25 C 19 9 41 4 51 17 C 61 6 82 11 83 25 "
         "C 98 27 98 46 83 48 Z"},
        {kScore, "M 14 36 C 24 26 34 30 40 38", 4.0f},
        {kScore, "M 58 24 C 66 18 74 22 76 30", 4.0f},
        {kOtherOver,
         "M 54 34 L 30 67 L 46 67 L 35 99 L 73 57 L 55 57 L 68 34 "
         "Z"},
        {kFlick, "M 21 55 L 14 74", 4.5f},
        {kFlick, "M 86 55 L 79 74", 4.5f}}},
      {"skyrend",
       {{kBody,
         "M 5 4 C 32 16 60 28 82 46 C 96 58 94 82 77 89 C 60 96 45 84 43 "
         "67 C 36 44 20 24 5 4 Z"},
        {kNick, "M 72 82 C 62 66 46 46 26 24", 5.0f},
        {kNick, "M 82 70 C 72 54 58 42 40 30", 4.0f},
        {kNick, "M 57 82 C 52 68 46 58 40 48", 4.0f},
        {kFlick, "M 30 72 L 12 48", 4.5f},
        {kFlick, "M 84 30 L 62 14", 4.5f}}},
      {"phantom rush",
       {{kOther, "M 44 27 L 78 17 L 90 23 L 76 30 Z"},
        {kOther, "M 44 71 L 76 72 L 88 79 L 74 84 Z"},
        {kBody, "M 38 41 L 80 35 L 98 49 L 80 62 L 38 60 Z"},
        {kNick, "M 44 50 L 88 49", 4.0f},
        {kLine, "M 35 33 L 35 68", 6.0f},
        {kFlick, "M 30 45 L 3 42", 5.5f},
        {kFlick, "M 30 56 L 1 59", 5.5f},
        {kFlick, "M 36 26 L 14 18", 4.5f},
        {kFlick, "M 36 76 L 12 84", 4.5f}}},
      {"tempest flurry",
       {{kBody, "M 36 74 L 7 32 L 4 12 L 20 22 L 48 64 Z"},
        {kBody, "M 64 74 L 93 32 L 96 12 L 80 22 L 52 64 Z"},
        {kNick, "M 40 68 L 11 22", 3.5f},
        {kNick, "M 60 68 L 89 22", 3.5f},
        {kOver, "M 42 70 L 42 20 L 50 2 L 58 20 L 58 70 Z"},
        {kNick, "M 50 12 L 50 64", 3.5f},
        {kOtherOver,
         "M 26 74 C 40 68 60 68 74 74 L 71 84 C 60 78 40 78 29 84 Z"},
        {kFlick, "M 50 84 L 50 99", 7.0f},
        {kFlick, "M 34 86 L 26 98", 5.5f},
        {kFlick, "M 66 86 L 74 98", 5.5f}}},
      {"cyclone",
       {{kBody,
         "M 50 20 C 72 20 82 36 82 52 C 82 80 52 99 18 95 C 38 90 48 84 50 "
         "80 C 28 80 18 66 18 50 C 18 22 48 2 82 6 C 62 11 52 16 50 20 Z"},
        {kHole,
         "M 50 37 C 58 37 64 43 64 51 C 64 59 57 65 50 65 C 42 65 36 58 36 "
         "51 C 36 43 42 37 50 37 Z"},
        {kNick, "M 74 52 C 74 70 60 84 40 90", 4.5f},
        {kNick, "M 26 50 C 26 32 40 16 60 11", 4.5f},
        {kScore, "M 58 30 C 68 33 73 42 73 50", 3.5f},
        {kScore, "M 42 71 C 32 68 27 60 27 52", 3.5f}}},
      {"severing moon",
       {{kBody,
         "M 66 3 C 32 5 10 32 15 60 C 20 87 50 102 80 90 C 56 85 40 68 40 "
         "46 C 40 28 50 12 66 3 Z"},
        {kNick, "M 24 38 C 22 58 34 80 56 88", 4.5f},
        {kScore, "M 31 34 C 30 44 32 54 36 62", 3.5f},
        {kOtherOver, "M 98 16 C 74 36 44 56 6 72 C 42 66 78 48 98 16 Z"},
        {kFlick, "M 72 62 L 92 50", 4.5f}}},
      // Windows.
      {"scorched earth",
       {{kOther,
         "M 50 1 L 59 25 L 80 8 L 77 33 L 99 31 L 82 51 L 98 66 L 74 74 L 26 "
         "74 L 2 66 L 18 51 L 1 31 L 23 33 L 20 8 L 41 25 Z"},
        {kOver,
         "M 5 97 C -4 84 5 69 19 73 C 23 60 40 60 45 72 L 55 72 C 60 60 77 60 "
         "81 73 C 95 69 104 84 95 97 Z"},
        {kScore, "M 15 88 C 14 80 21 77 27 82", 4.0f},
        {kScore, "M 73 82 C 79 77 86 80 85 88", 4.0f},
        {kOver,
         "M 44 6 L 56 6 L 57 14 L 53 17 L 53 31 L 69 29 L 70 38 L 57 40 L 56 "
         "78 L 50 93 L 44 78 L 43 40 L 30 38 L 31 29 L 47 31 L 47 17 L 43 14 "
         "Z"},
        {kNick, "M 50 46 L 50 76", 3.5f}}},
      {"heart of stone",
       {{kOther, "M 3 33 L 14 34 L 27 58 L 12 58 Z"},
        {kOther, "M 97 35 L 90 58 L 75 58 L 86 36 Z"},
        {kOtherOver, "M 20 12 L 33 20 L 43 58 L 27 58 L 14 27 Z"},
        {kOtherOver, "M 81 10 L 87 25 L 74 58 L 58 58 L 68 19 Z"},
        {kOtherOver, "M 49 1 L 61 16 L 58 58 L 42 58 L 38 17 Z"},
        {kNick, "M 50 9 L 50 52", 4.0f},
        {kNick, "M 23 20 L 34 52", 4.0f},
        {kNick, "M 79 18 L 67 52", 4.0f},
        {kOver,
         "M 5 60 L 25 55 L 50 60 L 74 54 L 95 59 C 96 82 77 99 51 98 C 24 99 "
         "4 83 5 60 Z"},
        {kScore, "M 16 69 C 22 82 34 88 50 88 C 66 88 79 82 84 68", 4.5f},
        {kScore, "M 30 69 C 36 76 43 78 51 78 C 59 78 66 75 70 68", 3.5f}}},
      {"sigma cut",
       {{kFlick, "M 2 62 L 24 30", 4.0f},
        {kFlick, "M 66 58 L 97 40", 4.0f},
        {kBody,
         "M 12 6 L 86 3 L 91 29 L 80 27 C 76 18 68 17 40 19 L 65 48 L 35 80 "
         "C 66 80 78 80 85 67 L 95 68 L 88 97 L 9 95 L 8 86 L 41 50 L 11 16 "
         "Z"},
        {kScore, "M 24 9 L 58 48", 3.5f},
        {kScore, "M 54 54 L 20 91", 3.5f}}},
      {"omega cut",
       {{kFlick, "M 1 40 C 4 20 16 7 30 1", 4.0f},
        {kFlick, "M 99 44 C 97 24 86 8 71 1", 4.0f},
        {kBody,
         "M 9 96 L 8 82 L 29 80 C 15 69 9 55 12 40 C 16 20 32 8 50 8 "
         "C 69 8 84 21 88 40 C 91 56 85 69 71 80 L 92 82 L 91 96 L 56 95 "
         "L 57 79 C 69 70 74 57 72 43 C 69 29 61 22 50 22 C 39 22 31 29 28 43 "
         "C 26 57 31 70 43 79 L 44 95 Z"},
        {kScore, "M 20 50 C 20 28 33 14 52 14", 3.5f}}},
      {"psi cut",
       {{kFlick, "M 2 58 C 5 74 14 86 27 93", 4.0f},
        {kFlick, "M 98 58 C 95 74 86 86 73 93", 4.0f},
        {kBody,
         "M 5 12 L 27 6 L 27 17 L 23 20 C 24 44 32 58 50 61 C 68 58 76 44 "
         "77 20 L 73 17 L 73 6 L 95 12 L 94 20 L 90 23 C 90 52 75 72 50 74 "
         "C 25 72 10 52 10 23 L 6 20 Z"},
        {kOver,
         "M 50 0 L 59 17 L 57 88 L 67 92 L 66 98 L 34 98 L 33 92 "
         "L 43 88 L 41 17 Z"},
        {kScore, "M 50 10 L 50 84", 3.5f}}},
      {"bag",
       {{kLine, "M 22 27 C 28 0 74 0 80 26", 6.5f},
        {kBody, "M 11 42 L 89 40 L 93 85 C 70 96 28 96 8 87 Z"},
        {kOver,
         "M 8 40 C 10 23 28 19 50 18 C 73 18 89 23 92 39 C 85 57 67 63 "
         "52 66 C 35 63 15 57 8 40 Z"},
        {kScore, "M 18 43 C 30 53 38 56 48 58", 3.5f},
        {kOtherOver, "M 44 56 L 59 55 L 58 75 L 45 75 Z"}}},
      {"quests",
       {{kBody, "M 24 16 L 84 12 L 80 84 L 20 88 Z"},
        {kOver,
         "M 14 14 C 8 5 16 1 26 3 L 88 1 C 98 2 97 17 88 18 L 28 22 C "
         "20 23 15 20 14 14 Z"},
        {kOver,
         "M 6 86 C 4 77 12 76 20 78 L 82 76 C 92 77 91 92 82 94 L 18 98 "
         "C 10 98 6 94 6 86 Z"},
        {kScore, "M 33 34 L 72 31", 5.0f},
        {kScore, "M 32 47 L 70 44", 5.0f},
        {kScore, "M 31 60 L 54 58", 5.0f}}},
      {"character",
       {{kBody,
         "M 50 5 C 79 5 90 30 87 56 L 86 84 L 61 96 L 59 66 L 41 66 L 39 "
         "96 L 14 84 L 13 56 C 10 30 21 5 50 5 Z"},
        {kHole, "M 20 49 C 30 44 40 46 45 53 L 44 57 C 36 54 28 56 21 58 Z"},
        {kHole, "M 80 49 C 70 44 60 46 55 53 L 56 57 C 64 54 72 56 79 58 Z"},
        {kNick, "M 50 8 L 50 44", 4.5f},
        {kScore, "M 24 68 L 33 84", 3.5f},
        {kScore, "M 76 68 L 67 84", 3.5f}}},
      {"guild",
       {{kBody,
         "M 50 3 L 90 13 C 92 46 82 80 50 98 C 18 80 8 46 10 13 L 50 3 Z"},
        {kHole,
         "M 50 14 L 80 21 C 81 46 74 72 50 87 C 26 72 19 46 20 21 L 50 14 Z"},
        {kOther, "M 50 21 L 50 80 C 31 67 25 46 26 26 L 50 21 Z"},
        {kScore, "M 57 40 L 74 36", 4.0f},
        {kScore, "M 57 54 L 71 50", 4.0f}}},
      {"skills",
       {{kBody, "M 48 21 C 35 10 17 11 5 17 L 7 83 C 21 76 37 78 48 89 Z"},
        {kBody, "M 53 21 C 65 10 83 11 95 17 L 93 83 C 79 76 63 78 53 89 Z"},
        {kScore, "M 13 32 C 23 28 34 30 42 37", 4.0f},
        {kScore, "M 14 47 C 24 43 34 45 42 52", 4.0f},
        {kScore, "M 15 62 C 24 58 34 60 42 67", 4.0f},
        {kScore, "M 58 37 C 68 30 78 28 88 32", 4.0f},
        {kHole,
         "M 73 43 C 82 50 86 58 79 65 C 73 70 65 67 64 60 C 64 54 71 "
         "52 73 43 Z"}}},
      {"craft",
       {{kBody, "M 27 15 L 65 9 L 86 25 L 83 42 L 62 40 L 30 46 Z"},
        {kScore, "M 36 23 L 62 19", 4.0f},
        {kOver, "M 45 38 L 58 36 L 55 96 L 41 95 Z"},
        {kScore, "M 50 52 L 48 86", 3.0f}}},
      {"chat",
       {{kBody,
         "M 6 12 C 30 5 70 4 95 11 C 98 30 97 50 93 66 L 50 70 L 28 94 L 27 "
         "71 L 8 69 C 3 50 3 30 6 12 Z"},
        {kScore, "M 22 29 L 78 26", 5.5f},
        {kScore, "M 22 46 L 60 44", 5.5f}}},
      {"settings",
       {{kBody, "M 41 20 L 44 3 L 56 3 L 59 20 Z", 0.0f, 8, 8.0f},
        {kBody,
         "M 50 16 C 69 16 84 31 84 50 C 84 69 69 84 50 84 C 31 84 16 69 "
         "16 50 C 16 31 31 16 50 16 Z"},
        {kHole,
         "M 50 36 C 58 36 64 42 64 50 C 64 58 58 65 50 64 C 42 64 36 58 "
         "36 50 C 36 42 42 36 50 36 Z"},
        {kScore, "M 25 45 C 27 34 35 26 45 24", 3.5f}}},
      // Items.
      {"sword",
       {{kBody, "M 35 58 L 78 13 L 93 6 L 88 22 L 43 66 Z"},
        {kNick, "M 43 60 L 84 17", 3.5f},
        {kOtherOver,
         "M 22 47 C 34 51 49 66 54 79 L 45 85 C 40 73 29 62 16 57 "
         "Z"},
        {kLine, "M 31 70 L 17 84", 9.0f},
        {kOther,
         "M 13 80 C 19 80 22 85 20 90 C 18 96 9 97 6 92 C 3 86 7 80 13 "
         "80 Z"}}},
      {"axe",
       {{kOther, "M 22 96 L 13 90 L 60 14 L 70 20 Z"},
        {kOver,
         "M 49 16 C 62 2 85 9 95 27 C 101 45 94 58 82 66 C 80 48 66 40 "
         "46 43 C 53 33 54 25 49 16 Z"},
        {kNick, "M 84 20 C 92 34 91 46 85 57", 4.0f},
        {kScore, "M 60 21 C 63 26 63 30 60 36", 3.0f}}},
      {"spear",
       {{kLine, "M 60 40 L 8 93", 7.0f},
        {kBody,
         "M 96 4 C 77 7 59 18 53 33 C 52 41 59 48 67 47 C 81 40 92 24 "
         "96 4 Z"},
        {kNick, "M 60 41 L 88 12", 4.0f},
        {kScore, "M 45 48 L 54 57", 3.5f},
        {kScore, "M 39 54 L 48 63", 3.5f}}},
      {"staff",
       {{kLine, "M 14 96 C 30 78 40 66 56 47", 8.0f},
        {kOther, "M 72 3 L 87 17 L 80 41 L 63 38 L 58 17 Z"},
        {kNick, "M 72 7 L 71 35", 3.5f},
        {kLine, "M 57 47 C 45 36 44 20 51 9", 6.0f},
        {kLine, "M 57 47 C 74 54 92 45 95 29", 6.0f}}},
      {"potion",
       {{kBody,
         "M 40 26 C 40 40 15 45 14 68 C 13 88 33 96 50 95 C 68 96 87 88 "
         "86 68 C 85 45 60 40 60 26 Z"},
        {kOther,
         "M 21 63 C 34 56 44 69 56 62 C 66 57 73 60 79 65 C 82 80 66 "
         "89 50 88 C 33 88 19 80 21 63 Z"},
        {kScore, "M 26 58 C 28 50 35 47 42 42", 4.5f},
        {kOver, "M 35 20 L 65 19 L 64 30 L 36 31 Z"},
        {kBody, "M 42 4 L 58 3 L 57 20 L 43 20 Z"}}},
      {"bone",
       {{kBody,
         "M 27 65 L 62 29 C 57 16 72 5 79 18 C 93 18 95 35 81 37 L 72 38 "
         "L 37 74 C 42 87 28 97 20 84 C 6 84 5 67 19 65 Z"},
        {kScore, "M 36 65 L 63 38", 3.5f},
        {kScore, "M 15 74 C 20 73 22 76 22 80", 3.0f},
        {kScore, "M 78 22 C 78 27 81 29 86 28", 3.0f}}},
      {"cap",
       {{kBody,
         "M 14 50 C 12 20 34 4 52 5 C 72 5 90 22 87 50 L 90 88 C 82 95 "
         "74 92 72 84 L 69 57 L 31 57 L 28 86 C 25 95 15 95 10 88 Z"},
        {kScore, "M 51 7 C 47 20 47 34 49 47", 4.0f},
        {kScore, "M 31 18 C 24 28 22 38 23 48", 3.5f},
        {kOver, "M 9 46 C 30 38 70 38 92 45 L 91 60 C 70 53 30 53 10 61 Z"},
        {kScore, "M 18 68 L 20 84", 3.0f},
        {kScore, "M 81 68 L 81 84", 3.0f}}},
      {"tunic",
       {{kBody,
         "M 32 9 L 43 16 L 57 16 L 69 8 L 97 28 L 87 49 L 75 42 L 77 90 "
         "L 50 95 L 23 91 L 26 42 L 13 49 L 3 29 Z"},
        {kNick, "M 50 14 L 50 42", 5.5f},
        {kScore, "M 25 66 C 40 70 60 70 76 65", 5.5f},
        {kScore, "M 42 26 L 58 32", 3.0f},
        {kScore, "M 36 74 L 34 88", 3.0f},
        {kScore, "M 64 74 L 66 88", 3.0f}}},
      {"trousers",
       {{kBody, "M 25 7 L 75 6 L 84 92 L 58 95 L 50 42 L 42 95 L 16 92 Z"},
        {kScore, "M 24 19 L 76 18", 4.5f},
        {kScore, "M 37 32 L 31 82", 3.5f},
        {kScore, "M 63 32 L 70 82", 3.5f}}},
      {"boots",
       {{kOther,
         "M 46 6 L 70 3 L 72 38 C 78 47 88 49 94 55 C 99 61 98 70 94 73 "
         "L 62 75 Z"},
        {kOver,
         "M 16 14 L 44 11 L 46 47 C 52 57 68 59 77 65 C 85 71 84 81 79 "
         "84 L 18 87 C 13 74 20 58 18 46 Z"},
        {kBody, "M 17 91 L 80 88 L 79 96 L 19 98 Z"},
        {kScore, "M 17 26 L 45 22", 4.0f},
        {kScore, "M 33 45 L 48 41", 3.0f},
        {kScore, "M 35 55 L 52 50", 3.0f}}},
      {"buckler",
       {{kBody,
         "M 50 4 C 77 4 96 24 96 50 C 96 77 76 96 50 96 C 23 96 4 76 4 "
         "50 C 4 23 24 4 50 4 Z"},
        {kRing,
         "M 50 15 C 70 15 85 30 85 50 C 85 70 70 85 50 85 C 30 85 15 70 "
         "15 50 C 15 30 30 15 50 15 Z",
         3.5f},
        {kNick, "M 50 20 L 50 36", 3.5f, 6, 12.0f},
        {kOtherOver,
         "M 50 35 C 59 35 65 42 65 50 C 65 59 58 65 50 65 C 41 65 "
         "35 58 35 50 C 35 41 42 35 50 35 Z"}}},
      {"cloak",
       {{kBody,
         "M 50 4 C 65 4 72 17 71 28 C 86 41 94 68 97 90 C 82 99 65 88 50 "
         "95 C 36 99 19 90 3 92 C 6 66 16 40 29 28 C 28 16 36 4 50 4 Z"},
        {kHole,
         "M 50 13 C 61 13 63 26 60 34 C 54 41 46 41 40 34 C 37 26 40 13 "
         "50 13 Z"},
        {kNick, "M 50 90 L 50 46", 4.5f},
        {kNick, "M 22 86 C 24 68 30 54 36 42", 4.0f},
        {kNick, "M 79 86 C 76 68 70 54 64 42", 4.0f}}},
      {"fish",
       {{kBody,
         "M 4 51 C 20 23 52 21 72 44 L 96 26 C 90 42 90 60 97 77 L 72 59 "
         "C 52 80 19 78 4 51 Z"},
        {kScore, "M 31 34 C 39 46 38 57 31 67", 4.5f},
        {kHole,
         "M 18 43 C 22 43 24 45 24 48 C 24 51 21 53 18 52 C 14 52 14 43 "
         "18 43 Z"},
        {kScore, "M 45 38 C 49 43 49 47 46 52", 3.0f},
        {kScore, "M 56 42 C 60 47 60 51 57 56", 3.0f},
        {kScore, "M 45 58 C 49 61 49 64 47 67", 3.0f}}},
      {"rod",
       {{kLine, "M 6 96 C 36 62 62 32 82 6", 6.5f},
        {kFlick, "M 97 72 C 101 50 96 26 82 6", 3.0f},
        {kLine, "M 97 70 C 98 84 82 86 81 74", 4.5f},
        {kOtherOver,
         "M 29 60 C 37 60 43 66 43 74 C 43 82 36 87 29 87 C 21 87 "
         "16 81 16 74 C 16 66 21 60 29 60 Z"}}},
      {"coin",
       {{kBody,
         "M 50 6 C 76 5 95 25 94 51 C 94 77 75 95 49 94 C 24 94 5 76 6 "
         "49 C 6 24 25 6 50 6 Z"},
        {kRing,
         "M 50 17 C 69 17 83 31 83 50 C 83 69 69 83 50 83 C 31 83 17 69 "
         "17 50 C 17 31 31 17 50 17 Z",
         3.5f},
        {kHole,
         "M 48 26 C 62 38 68 52 60 63 C 53 72 38 70 36 58 C 35 49 47 "
         "42 48 26 Z"}}},
      {"horse",
       {{kBody,
         "M 37 97 C 40 78 34 67 24 66 C 11 67 4 58 9 47 L 32 22 L 33 5 L "
         "46 16 C 72 18 93 48 95 97 Z"},
        {kNick, "M 50 24 C 66 38 78 62 82 92", 4.5f},
        {kNick, "M 48 34 C 60 48 68 68 71 92", 4.0f},
        {kHole, "M 32 33 C 36 32 39 34 38 38 C 35 41 31 39 32 33 Z"},
        {kScore, "M 13 53 C 17 52 20 54 21 57", 3.0f}}},
      // Map and nameplates.
      {"skull",
       {{kBody,
         "M 50 3 C 81 3 96 26 94 48 C 92 61 85 67 79 71 L 77 86 C 68 90 "
         "60 90 50 90 C 40 90 32 90 23 86 L 21 71 C 15 67 8 61 6 48 C 4 "
         "26 19 3 50 3 Z"},
        {kHole,
         "M 20 45 C 24 36 40 37 43 48 C 44 60 31 66 23 59 C 18 55 18 49 "
         "20 45 Z"},
        {kHole,
         "M 80 43 C 75 35 60 37 57 48 C 56 60 70 65 77 58 C 82 54 82 48 "
         "80 43 Z"},
        {kHole, "M 50 57 L 57 71 L 50 69 L 43 71 Z"},
        {kNick, "M 36 90 L 37 76", 4.0f},
        {kNick, "M 45 91 L 45 78", 4.0f},
        {kNick, "M 55 91 L 55 78", 4.0f},
        {kNick, "M 64 90 L 63 76", 4.0f},
        {kNick, "M 66 4 L 61 17 L 69 25 L 66 33", 4.0f},
        {kScore, "M 12 34 C 14 26 18 20 24 15", 3.5f},
        {kScore, "M 19 38 C 21 31 24 27 29 23", 3.0f}}},
      {"spider",
       {{kLine, "M 42 52 C 30 40 20 36 6 44", 5.0f},
        {kLine, "M 42 56 C 28 52 16 56 6 70", 5.0f},
        {kLine, "M 44 46 C 34 30 26 20 12 18", 5.0f},
        {kLine, "M 44 62 C 34 68 26 80 24 96", 5.0f},
        {kLine, "M 58 52 C 70 40 80 36 94 44", 5.0f},
        {kLine, "M 58 56 C 72 52 84 56 94 70", 5.0f},
        {kLine, "M 56 46 C 66 30 74 20 88 18", 5.0f},
        {kLine, "M 56 62 C 66 68 74 80 76 96", 5.0f},
        {kBody,
         "M 50 48 C 66 48 74 62 70 76 C 66 90 58 96 50 96 C 42 96 34 90 "
         "30 76 C 26 62 34 48 50 48 Z"},
        {kBody, "M 50 28 C 60 28 64 38 60 46 L 40 46 C 36 38 40 28 50 28 Z"},
        {kHole, "M 44 36 L 48 40 L 43 42 Z"},
        {kHole, "M 56 36 L 57 42 L 52 40 Z"},
        {kHole, "M 44 62 L 56 62 L 50 72 L 56 84 L 44 84 L 50 72 Z"}}},
      {"claws",
       {{kBody, "M 22 4 C 34 28 34 62 16 96 C 20 62 18 34 10 14 Z"},
        {kBody, "M 48 2 C 60 28 60 66 42 98 C 46 64 44 34 34 10 Z"},
        {kBody, "M 74 4 C 86 30 86 62 68 96 C 72 62 70 34 60 12 Z"},
        {kBody, "M 94 14 C 100 34 100 56 88 80 C 90 56 90 38 84 22 Z"}}},
      {"gate",
       {{kBody, "M 8 96 L 12 30 L 32 28 L 32 96 Z"},
        {kBody, "M 68 96 L 68 28 L 88 30 L 92 96 Z"},
        {kBody, "M 4 22 L 50 4 L 96 22 L 94 32 L 6 32 Z"}}},
      {"fire",
       {{kBody,
         "M 30 70 C 14 50 34 42 30 20 C 46 32 46 44 50 48 C 58 38 56 20 "
         "50 4 C 72 20 84 44 72 62 C 66 74 40 80 30 70 Z"},
        {kNick, "M 46 72 C 56 66 60 56 57 42", 6.0f},
        {kLine, "M 14 94 L 86 78", 9.0f},
        {kLine, "M 14 78 L 86 94", 9.0f}}},
  });
  return *drawings;
}

std::map<std::string, Icon, std::less<>> Cut() {
  std::map<std::string, Icon, std::less<>> icons;
  for (const Named& named : Drawings()) {
    Icon& icon = icons[named.name];
    for (const Line& line : named.lines) {
      const bool open = line.kind == kLine || line.kind == kFlick ||
                        line.kind == kScore || line.kind == kNick;
      Path path = Drawn(line.path, 7);
      if (!open) {
        path = Clockwise(path);
      } else if (path.size() == 2) {
        path = Between(path.front(), path.back());
      }
      for (int turn = 0; turn < line.times; ++turn) {
        const float degrees = line.from + 360.0f * static_cast<float>(turn) /
                                              static_cast<float>(line.times);
        icon.marks.push_back(
            {.kind = line.kind,
             .width = line.width,
             .path = Turned(path, {50.0f, 50.0f},
                            degrees * std::numbers::pi_v<float> / 180.0f)});
      }
    }
  }
  return icons;
}

const std::map<std::string, Icon, std::less<>>& Icons() {
  static const absl::NoDestructor<std::map<std::string, Icon, std::less<>>>
      icons(Cut());
  return *icons;
}

bool Solid(Kind kind) {
  return kind == kBody || kind == kOther || kind == kOver || kind == kOtherOver;
}

}  // namespace

const Icon& IconNamed(std::string_view name) {
  static const absl::NoDestructor<Icon> none;
  const auto found = Icons().find(name);
  return found != Icons().end() ? found->second : *none;
}

std::vector<std::string_view> IconNames() {
  std::vector<std::string_view> names;
  for (const Named& named : Drawings()) {
    names.emplace_back(named.name);
  }
  return names;
}

Path Placed(const Path& path, ImVec2 centre, float size, float turn) {
  const float scale = size / 100.0f;
  const float c = std::cos(turn) * scale;
  const float s = std::sin(turn) * scale;
  Path out = path;
  for (ImVec2& point : out) {
    const float x = point.x - 50.0f;
    const float y = point.y - 50.0f;
    point = {centre.x + x * c - y * s, centre.y + x * s + y * c};
  }
  return out;
}

void DrawIcon(ImDrawList* draw, const Icon& icon, ImVec2 centre, float size,
              const IconInks& inks, float turn) {
  // Direction of the light in radians, for the hatching.
  constexpr float kLight = 0.62f;
  const float scale = size / 100.0f;
  uint32_t cut = 0;
  for (const Mark& mark : icon.marks) {
    const Path path = Placed(mark.path, centre, size, turn);
    const float width = mark.width * scale;
    switch (mark.kind) {
      case kOver:
      case kOtherOver:
        Stroke(draw, path, Even(9.0f * scale), inks.cut, true);
        [[fallthrough]];
      case kBody:
      case kOther:
        Fill(draw, path,
             mark.kind == kOther || mark.kind == kOtherOver ? inks.other
                                                            : inks.body);
        if (inks.hatched > 0.0f) {
          Hatch(draw, path, kLight, inks.hatched * scale,
                std::min(3.4f * inks.hatched, 30.0f) * scale,
                0.5f * inks.hatched * scale, ++cut, inks.cut);
        }
        break;
      case kLine:
        Stroke(draw, path, Even(width), inks.body);
        break;
      case kFlick:
        Stroke(draw, path, Tapering(width * 1.2f), inks.body);
        break;
      case kHole:
        Fill(draw, path, inks.cut);
        break;
      case kScore:
        Stroke(draw, path, Swelling(width * 1.15f), inks.cut);
        break;
      case kNick:
        Stroke(draw, path, Tapering(width * 1.35f), inks.cut);
        break;
      case kRing:
        Stroke(draw, path, Even(width), inks.cut, true);
        break;
    }
  }
}

void DrawSilhouette(ImDrawList* draw, const Icon& icon, ImVec2 centre,
                    float size, ImU32 color, float grown, float turn) {
  for (const Mark& mark : icon.marks) {
    const Path path = Placed(mark.path, centre, size, turn);
    if (Solid(mark.kind)) {
      Fill(draw, path, color);
      Stroke(draw, path, Even(2.0f * grown), color, true);
    } else if (mark.kind == kLine || mark.kind == kFlick) {
      Stroke(draw, path, Even(mark.width * size / 100.0f + 2.0f * grown),
             color);
    }
  }
}

}  // namespace nanommo::looks

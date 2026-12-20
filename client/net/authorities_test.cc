#include "client/net/authorities.h"

#include <cstdlib>
#include <filesystem>  // NOLINT(build/c++17)
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

#include "absl/status/statusor.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

#include "client/net/servers.h"

namespace {

// Two authorities' certificates, each with the fingerprint that
// openssl x509 -fingerprint -sha256 prints for it.
constexpr char kPem[] = R"(-----BEGIN CERTIFICATE-----
MIIBUTCB+KADAgECAhQ1XAUbHLzuf36fOo2OM3ZLL5G9/zAKBggqhkjOPQQDAjAP
MQ0wCwYDVQQDDARvdXJzMB4XDTI2MTIxMjE3MTkwOVoXDTI2MTIxMzE3MTkwOVow
DzENMAsGA1UEAwwEb3VyczBZMBMGByqGSM49AgEGCCqGSM49AwEHA0IABPuczjWr
vuiIuFEvOYj5xbJElz3vkN/ZcDyo3ZJC16/iCfzqvaHwwI51ssP2vv1EAQ/d2GLN
CCsXIiZMDDULRDujMjAwMB0GA1UdDgQWBBR2UEtQluNOox+oJlptXrU6pCZfQjAP
BgNVHRMBAf8EBTADAQH/MAoGCCqGSM49BAMCA0gAMEUCIFTINW8e0ckl2jClnhxE
ATLs+GK9uq3PIL8zZze2Td2LAiEAuAHnHY+XDadJzYrmrDr7fZ2kmtiI1GOGD/RJ
j4z2IWI=
-----END CERTIFICATE-----
)";
constexpr char kFingerprint[] =
    "99:DA:09:AF:25:03:30:F4:EE:10:D6:12:44:FE:66:07:"
    "37:60:F3:B9:EC:24:A8:31:CC:F0:9F:0F:CE:B3:45:F2";
constexpr char kOtherPem[] = R"(-----BEGIN CERTIFICATE-----
MIIBVTCB/KADAgECAhRuv9RBnQvrXHV5kbW/rZ6y/aN/VzAKBggqhkjOPQQDAjAR
MQ8wDQYDVQQDDAZ0aGVpcnMwHhcNMjYxMjEyMTcxOTA5WhcNMjYxMjEzMTcxOTA5
WjARMQ8wDQYDVQQDDAZ0aGVpcnMwWTATBgcqhkjOPQIBBggqhkjOPQMBBwNCAATQ
CodL9zf218XsZE70lfKO8dkMcSUHlEBC5N0n2xuarBM124872aCjA/Zz+I14fE5t
UVnX9xrVD6lH/G3FkjniozIwMDAdBgNVHQ4EFgQUyCi6CHDmCKmTeG28uAzylxjG
gW8wDwYDVR0TAQH/BAUwAwEB/zAKBggqhkjOPQQDAgNIADBFAiA/2FdM8sA9pxe2
pZwZhsNB8kXRFus61UA+NGdZu4DTRwIhAOKIO1aGwBpl2jqRek3dOsa6j3YiNMSY
Zo1NpdVSAjIE
-----END CERTIFICATE-----
)";
constexpr char kOtherFingerprint[] =
    "BA:71:4B:46:82:BE:B4:C1:74:5B:0E:2F:77:42:D7:0B:"
    "CE:36:F9:DC:52:B9:C0:34:52:A8:74:2F:D2:2E:11:A2";

std::string Folder() { return testing::TempDir() + "authorities"; }

std::string Read(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  std::stringstream text;
  text << in.rdbuf();
  return text.str();
}

// A file of the test's own, in the folder, with the text in it.
std::string Written(const std::string& host, const std::string& text) {
  const std::string file = *nanommo::AuthorityFile(Folder(), host, 7778);
  std::filesystem::create_directories(Folder());
  std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
  return file;
}

// Sets NANOMMO_TLS_CA, or takes it away, which Windows does by setting it
// empty.
void SetOurs(const char* file) {
#if defined(_WIN32)
  _putenv_s("NANOMMO_TLS_CA", file == nullptr ? "" : file);
#else
  if (file == nullptr) {
    unsetenv("NANOMMO_TLS_CA");
  } else {
    setenv("NANOMMO_TLS_CA", file, 1);
  }
#endif
}

// Runs each test without NANOMMO_TLS_CA, from a folder with someone else's
// tls/ca.crt in it, as a download unpacked beside one would be, and goes back
// after. The folder is named after the test, which keeps tests that ctest runs
// side by side off each other's files.
class TrustTest : public testing::Test {
 protected:
  void SetUp() override {
    here_ = std::filesystem::current_path();
    const std::filesystem::path beside =
        std::filesystem::path(testing::TempDir()) /
        absl::StrCat(
            "beside-",
            testing::UnitTest::GetInstance()->current_test_info()->name());
    std::filesystem::create_directories(beside / "tls");
    std::ofstream(beside / "tls" / "ca.crt", std::ios::binary) << kOtherPem;
    std::filesystem::current_path(beside);
    SetOurs(nullptr);
  }
  void TearDown() override {
    std::filesystem::current_path(here_);
    SetOurs(nullptr);
  }

 private:
  std::filesystem::path here_;
};

}  // namespace

TEST(Authorities, NamesTheFileAfterTheAddress) {
  EXPECT_EQ(*nanommo::AuthorityFile(Folder(), "192.168.1.20", 7778),
            (std::filesystem::path(Folder()) / "server-192.168.1.20_7778.pem")
                .string());
  EXPECT_EQ(
      *nanommo::AuthorityFile(Folder(), "Play.Example.com", 7800),
      (std::filesystem::path(Folder()) / "server-play.example.com_7800.pem")
          .string());
  // Windows takes nul.example.com_7778.pem for its device, and not this one.
  EXPECT_EQ(
      std::filesystem::path(*nanommo::AuthorityFile(Folder(), "nul", 7778))
          .filename(),
      "server-nul_7778.pem");
}

// Each host refused beside one that names a file.
TEST(Authorities, KeepsAPathOutOfTheFileName) {
  const auto named = [](const std::string& host) {
    return nanommo::AuthorityFile(Folder(), host, 7778).ok();
  };
  EXPECT_FALSE(named("../x"));
  EXPECT_FALSE(named(".."));
  EXPECT_FALSE(named(".x"));
  EXPECT_TRUE(named("x"));
  EXPECT_FALSE(named("a/b"));
  EXPECT_FALSE(named("a\\b"));
  EXPECT_TRUE(named("a.b"));
  EXPECT_FALSE(named("c:"));
  EXPECT_FALSE(named("C:\\x"));
  EXPECT_TRUE(named("c"));
  EXPECT_FALSE(named(""));
  EXPECT_FALSE(named(std::string("a\0b", 3)));
  EXPECT_FALSE(named(std::string(254, 'a')));
  EXPECT_TRUE(named(std::string(253, 'a')));
  EXPECT_FALSE(nanommo::AuthorityFile(Folder(), "x", 0).ok());
}

// The fingerprint of a saved authority is the one openssl prints for it.
TEST(Authorities, KeepsTheAuthorityWithTheDayItWasTrusted) {
  const std::string file = *nanommo::AuthorityFile(Folder(), "kept", 7778);
  std::filesystem::remove(file);
  EXPECT_EQ(nanommo::ReadAuthority(file), std::nullopt);

  ASSERT_TRUE(nanommo::SaveAuthority(file, "kept", kPem, "2026-12-11").ok());
  const std::optional<nanommo::SavedAuthority> saved =
      nanommo::ReadAuthority(file);
  ASSERT_TRUE(saved);
  EXPECT_EQ(saved->day, "2026-12-11");
  EXPECT_EQ(saved->fingerprint, kFingerprint);
  EXPECT_EQ(Read(file),
            std::string("# trusted for kept on 2026-12-11\n") + kPem);
#if !defined(_WIN32)
  using std::filesystem::perms;
  EXPECT_EQ(std::filesystem::status(file).permissions(),
            perms::owner_read | perms::owner_write);
  EXPECT_EQ(std::filesystem::status(Folder()).permissions(), perms::owner_all);
#endif
}

// Trusted again, the file has the new one alone, without a .new beside it.
TEST(Authorities, ReplacesTheAuthority) {
  const std::string file = *nanommo::AuthorityFile(Folder(), "changed", 7778);
  ASSERT_TRUE(nanommo::SaveAuthority(file, "changed", kPem, "2026-12-11").ok());
  ASSERT_TRUE(
      nanommo::SaveAuthority(file, "changed", kOtherPem, "2026-12-12").ok());
  EXPECT_EQ(nanommo::ReadAuthority(file)->day, "2026-12-12");
  EXPECT_EQ(nanommo::ReadAuthority(file)->fingerprint, kOtherFingerprint);
  EXPECT_FALSE(std::filesystem::exists(file + ".new"));
}

// A careful player can copy a server's ca.crt in by hand, without the line.
TEST(Authorities, TakesAFileCopiedByHand) {
  const std::optional<nanommo::SavedAuthority> copied =
      nanommo::ReadAuthority(Written("copied", kPem));
  ASSERT_TRUE(copied);
  EXPECT_EQ(copied->day, "");
  EXPECT_EQ(copied->fingerprint, kFingerprint);
}

// A file cut short, as a computer that lost its power can leave one, or
// garbled, holds no certificate, which the login screen asks about.
TEST(Authorities, TellsAFileWithoutACertificateApart) {
  const std::optional<nanommo::SavedAuthority> cut = nanommo::ReadAuthority(
      Written("cut", "# trusted for cut on 2026-12-11\n"));
  ASSERT_TRUE(cut);
  EXPECT_EQ(cut->day, "2026-12-11");
  EXPECT_EQ(cut->fingerprint, "");
  EXPECT_EQ(nanommo::ReadAuthority(Written("empty", ""))->fingerprint, "");
  EXPECT_EQ(nanommo::ReadAuthority(
                Written("garbled", std::string(kPem).substr(0, 100)))
                ->fingerprint,
            "");
}

// What the player trusted for the address comes before ours, which covers the
// servers they haven't, in a download and in a developer's build.
TEST_F(TrustTest, TakesTheOneTrustedForTheAddressBeforeOurs) {
  const std::string saved = *nanommo::AuthorityFile(Folder(), "order", 7778);
  std::filesystem::remove(saved);
  SetOurs("ours.crt");
  EXPECT_EQ(nanommo::AuthorityFor(saved, true), "ours.crt");
  EXPECT_EQ(nanommo::AuthorityFor(saved, false), "ours.crt");

  ASSERT_TRUE(nanommo::SaveAuthority(saved, "order", kPem, "2026-12-12").ok());
  EXPECT_EQ(nanommo::AuthorityFor(saved, true), saved);
  EXPECT_EQ(nanommo::AuthorityFor(saved, false), saved);
}

// A download asks its player about a server it hasn't met, whatever tls/ca.crt
// the folder it starts in has, which a developer's build takes, or the
// repository's.
TEST_F(TrustTest, LeavesATlsFolderToADevelopersBuild) {
  const std::string saved = *nanommo::AuthorityFile(Folder(), "unmet", 7778);
  std::filesystem::remove(saved);
  EXPECT_EQ(nanommo::AuthorityFor(saved, true), std::nullopt);
  const std::optional<std::string> developers =
      nanommo::AuthorityFor(saved, false);
  ASSERT_TRUE(developers);
  EXPECT_TRUE(developers->ends_with("tls/ca.crt")) << *developers;
}

// The login server names a world's host, and a world the host it hands a
// player to, which have to be addresses a player could type, as the
// certificate's check skips an empty name and stops at a NUL.
TEST_F(TrustTest, RefusesAWorldAtAnAddressThatIsntOne) {
  const std::string ours = testing::TempDir() + "ours.crt";
  std::ofstream(ours, std::ios::binary) << kPem;
  SetOurs(ours.c_str());
  absl::StatusOr<std::unique_ptr<nanommo::Servers>> servers =
      nanommo::Servers::Create("127.0.0.1:9", false);
  ASSERT_TRUE(servers.ok()) << servers.status();

  for (const std::string& host :
       {std::string(), std::string("127.0.0.1\0x", 11),
        std::string("evil.example/x")}) {
    nanommo::protocol::WorldListing world;
    world.set_name("Ember");
    world.set_host(host);
    world.set_port(7777);
    absl::StatusOr<std::unique_ptr<nanommo::Link>> entered =
        (*servers)->Enter(world, "token");
    ASSERT_FALSE(entered.ok());
    EXPECT_TRUE(absl::StrContains(entered.status().message(), "isn't one"))
        << entered.status();

    nanommo::protocol::Move move;
    move.set_host(host);
    move.set_port(7777);
    absl::StatusOr<std::unique_ptr<nanommo::Link>> moved =
        (*servers)->Move(move);
    ASSERT_FALSE(moved.ok());
    EXPECT_TRUE(absl::StrContains(moved.status().message(), "isn't one"))
        << moved.status();
  }
}

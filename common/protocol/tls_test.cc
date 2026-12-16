#include "common/protocol/tls.h"

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>  // NOLINT(build/c++17)
#include <fstream>
#include <memory>
#include <regex>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/escaping.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"
#include "asio/buffer.hpp"
#include "asio/error.hpp"
#include "asio/io_context.hpp"
#include "asio/ip/address.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/ssl/stream_base.hpp"
#include "common/content/text.h"
#include "common/protocol/login_client.h"
#include "common/protocol/nanommo.pb.h"
#include "gtest/gtest.h"

namespace {

// Two authorities the build made for this test: ours, and someone else's.
constexpr char kOurs[] = NANOMMO_TEST_TLS "/ours/";
constexpr char kTheirs[] = NANOMMO_TEST_TLS "/theirs/";

// Why a client that checks the certificate for host's name can't shake hands
// with the server, over this machine's loopback: empty when it can.
std::string Refusal(asio::ssl::context& server_tls,
                    asio::ssl::context& client_tls, const std::string& host) {
  asio::io_context io;
  asio::ip::tcp::acceptor acceptor(io,
                                   {asio::ip::make_address("127.0.0.1"), 0});
  nanommo::TlsStream server(io, server_tls);
  nanommo::TlsStream client(io, client_tls);
  EXPECT_TRUE(nanommo::ExpectName(client, host).ok());

  acceptor.async_accept(server.lowest_layer(), [&](std::error_code error) {
    if (!error) {
      server.async_handshake(asio::ssl::stream_base::server,
                             [](std::error_code) {});
    }
  });
  std::error_code result = asio::error::not_connected;
  client.lowest_layer().async_connect(
      acceptor.local_endpoint(), [&](std::error_code error) {
        if (!error) {
          client.async_handshake(
              asio::ssl::stream_base::client,
              [&](std::error_code handshake) { result = handshake; });
        }
      });
  io.run();
  return result ? nanommo::HandshakeError(client, host, result) : "";
}

// A server on this machine's loopback, on a thread of its own, which shakes
// hands with each client that connects, and counts the handshakes that
// succeeded and the bytes the clients send after, until it's gone.
class Server {
 public:
  explicit Server(asio::ssl::context tls) : tls_(std::move(tls)) {
    Accept();
    thread_ = std::thread([this] { io_.run(); });
  }
  ~Server() {
    io_.stop();
    thread_.join();
  }

  uint16_t port() const { return acceptor_.local_endpoint().port(); }

  // The bytes heard after the handshakes, once as many clients as given have
  // closed their connections, or after two seconds.
  std::size_t HeardOnceClosed(int clients) const {
    const auto until =
        std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (closed_ < clients && std::chrono::steady_clock::now() < until) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return heard_;
  }

  int Shaken() const { return shaken_; }

 private:
  using Buffer = std::array<char, 256>;

  void Accept() {
    auto stream = std::make_shared<nanommo::TlsStream>(io_, tls_);
    acceptor_.async_accept(stream->lowest_layer(), [this, stream](
                                                       std::error_code error) {
      if (!error) {
        stream->async_handshake(asio::ssl::stream_base::server,
                                [this, stream](std::error_code error) {
                                  if (!error) {
                                    ++shaken_;
                                    Hear(stream, std::make_shared<Buffer>());
                                  }
                                });
      }
      Accept();
    });
  }

  void Hear(const std::shared_ptr<nanommo::TlsStream>& stream,
            const std::shared_ptr<Buffer>& buffer) {
    stream->async_read_some(
        asio::buffer(*buffer),
        [this, stream, buffer](std::error_code error, std::size_t size) {
          heard_ += size;
          if (error) {
            ++closed_;
            return;
          }
          Hear(stream, buffer);
        });
  }

  asio::io_context io_;
  asio::ssl::context tls_;
  asio::ip::tcp::acceptor acceptor_{io_,
                                    {asio::ip::make_address("127.0.0.1"), 0}};
  std::atomic<std::size_t> heard_ = 0;
  std::atomic<int> shaken_ = 0;
  std::atomic<int> closed_ = 0;
  std::thread thread_;
};

// The text of a certificate file, with its lines ending in \n. OpenSSL on
// Windows writes the build's certificates with \r\n, which ReadFile keeps,
// while it writes one in memory, as a learned authority is, with \n.
std::string Read(const std::string& path) {
  absl::StatusOr<std::string> text = nanommo::ReadFile(path);
  return text.ok() ? absl::StrReplaceAll(*text, {{"\r\n", "\n"}}) : "";
}

// A file of the test's own, with text in it, for a server's chain or a
// learned authority, in a folder named after the test, which keeps tests that
// ctest runs side by side off each other's files.
std::string Write(const std::string& name, const std::string& text) {
  const testing::TestInfo* test =
      testing::UnitTest::GetInstance()->current_test_info();
  const std::filesystem::path folder =
      std::filesystem::path(testing::TempDir()) /
      absl::StrCat(test->test_suite_name(), ".", test->name());
  std::filesystem::create_directories(folder);
  const std::filesystem::path path = folder / name;
  std::ofstream(path, std::ios::binary) << text;
  return path.string();
}

// The servers' certificate alone, which server.crt starts with, from the
// authority's folder.
std::string Alone(const std::string& folder) {
  const std::string chain = Read(absl::StrCat(folder, "server.crt"));
  constexpr char kEnd[] = "-----END CERTIFICATE-----\n";
  return chain.substr(0, chain.find(kEnd) + std::string(kEnd).size());
}

// A server that sends the chain in the file, with the servers' key from the
// authority's folder, ours unless it's given.
asio::ssl::context SendingChain(const std::string& chain,
                                const std::string& folder = kOurs) {
  absl::StatusOr<asio::ssl::context> tls =
      nanommo::ServerTls(chain, absl::StrCat(folder, "server.key"));
  EXPECT_TRUE(tls.ok()) << tls.status();
  return *std::move(tls);
}

using Bio = std::unique_ptr<BIO, decltype(&BIO_free)>;
using Certificate = std::unique_ptr<X509, decltype(&X509_free)>;
using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;

Certificate CertificateIn(const std::string& path) {
  const Bio in(BIO_new_file(path.c_str(), "r"), BIO_free);
  return {in ? PEM_read_bio_X509(in.get(), nullptr, nullptr, nullptr) : nullptr,
          X509_free};
}

Key KeyIn(const std::string& path) {
  const Bio in(BIO_new_file(path.c_str(), "r"), BIO_free);
  return {in ? PEM_read_bio_PrivateKey(in.get(), nullptr, nullptr, nullptr)
             : nullptr,
          EVP_PKEY_free};
}

std::string Pem(X509* certificate) {
  const Bio out(BIO_new(BIO_s_mem()), BIO_free);
  PEM_write_bio_X509(out.get(), certificate);
  char* text = nullptr;
  const auto size = BIO_get_mem_data(out.get(), &text);
  return {text, static_cast<std::size_t>(size)};
}

// A certificate for key, named name, which issuer signs with its key, an
// authority's when it's one and otherwise the servers', at the names in
// names, which are this machine's unless they're given.
Certificate Signed(EVP_PKEY* key, const char* name, X509* issuer,
                   EVP_PKEY* issuer_key, bool authority,
                   const char* names = "DNS:localhost,IP:127.0.0.1") {
  Certificate made(X509_new(), X509_free);
  X509_set_version(made.get(), X509_VERSION_3);
  ASN1_INTEGER_set(X509_get_serialNumber(made.get()), 2);
  X509_gmtime_adj(X509_getm_notBefore(made.get()), 0);
  X509_gmtime_adj(X509_getm_notAfter(made.get()), 3600);
  X509_NAME_add_entry_by_txt(
      X509_get_subject_name(made.get()), "CN", MBSTRING_ASC,
      reinterpret_cast<const unsigned char*>(name), -1, -1, 0);
  X509_set_issuer_name(made.get(), X509_get_subject_name(issuer));
  X509_set_pubkey(made.get(), key);
  X509V3_CTX context;
  X509V3_set_ctx(&context, issuer, made.get(), nullptr, nullptr, 0);
  X509_EXTENSION* extension = X509V3_EXT_conf_nid(
      nullptr, &context,
      authority ? NID_basic_constraints : NID_subject_alt_name,
      authority ? "critical,CA:TRUE" : names);
  X509_add_ext(made.get(), extension, -1);
  X509_EXTENSION_free(extension);
  X509_sign(made.get(), issuer_key, EVP_sha256());
  return made;
}

// A chain of a certificate our authority signs for the servers' key at the
// names in names, then our authority, in a file of the test's own.
std::string OursAt(const std::string& file,
                   const char* names = "DNS:localhost,IP:127.0.0.1") {
  const Key authority_key = KeyIn(absl::StrCat(kOurs, "ca.key"));
  const Key servers_key = KeyIn(absl::StrCat(kOurs, "server.key"));
  const Certificate authority = CertificateIn(absl::StrCat(kOurs, "ca.crt"));
  if (!authority_key || !servers_key || !authority) {
    ADD_FAILURE() << "couldn't read our authority from " << kOurs;
    return Write(file, "");
  }
  const Certificate made =
      Signed(servers_key.get(), "nanoMMO servers", authority.get(),
             authority_key.get(), false, names);
  return Write(file, Pem(made.get()) + Pem(authority.get()));
}

// The SHA-256 of the certificate in the file, in hexadecimal.
std::string Sha256Of(const std::string& path) {
  std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
  unsigned int size = 0;
  X509_digest(CertificateIn(path).get(), EVP_sha256(), digest.data(), &size);
  return absl::AsciiStrToUpper(absl::BytesToHexString(
      std::string_view(reinterpret_cast<const char*>(digest.data()), size)));
}

}  // namespace

TEST(Tls, TrustsOurAuthorityOnly) {
  absl::StatusOr<asio::ssl::context> server = nanommo::ServerTls(
      absl::StrCat(kOurs, "server.crt"), absl::StrCat(kOurs, "server.key"));
  absl::StatusOr<asio::ssl::context> ours =
      nanommo::ClientTls(absl::StrCat(kOurs, "ca.crt"));
  absl::StatusOr<asio::ssl::context> theirs =
      nanommo::ClientTls(absl::StrCat(kTheirs, "ca.crt"));
  ASSERT_TRUE(server.ok() && ours.ok() && theirs.ok());

  EXPECT_EQ(Refusal(*server, *ours, "localhost"), "");
  EXPECT_EQ(Refusal(*server, *ours, "127.0.0.1"), "");
  const std::string theirs_refusal = Refusal(*server, *theirs, "localhost");
  EXPECT_TRUE(
      absl::StrContains(theirs_refusal, "isn't from the authority we trust"))
      << theirs_refusal;
  EXPECT_FALSE(nanommo::ClientTls(absl::StrCat(kOurs, "missing.crt")).ok());
}

// The certificate names localhost, 127.0.0.1, login and server, and nothing
// else, so a client that asks for another name or address is told which.
TEST(Tls, SaysWhichNameTheCertificateLacks) {
  absl::StatusOr<asio::ssl::context> server = nanommo::ServerTls(
      absl::StrCat(kOurs, "server.crt"), absl::StrCat(kOurs, "server.key"));
  absl::StatusOr<asio::ssl::context> ours =
      nanommo::ClientTls(absl::StrCat(kOurs, "ca.crt"));
  ASSERT_TRUE(server.ok() && ours.ok());

  EXPECT_TRUE(absl::StrContains(Refusal(*server, *ours, "nanommo.example.com"),
                                "doesn't name nanommo.example.com"));
  EXPECT_TRUE(absl::StrContains(Refusal(*server, *ours, "192.168.1.20"),
                                "scripts/certificates.sh tls 192.168.1.20"));
}

// The fingerprint the player compares is the SHA-256 of the certificate the
// client saves, which the owner's ca.crt has too.
TEST(LearnAuthority, LearnsTheAuthorityAtTheEndOfTheChain) {
  Server server(SendingChain(absl::StrCat(kOurs, "server.crt")));

  absl::StatusOr<nanommo::LearnedAuthority> learned =
      nanommo::LearnAuthority("127.0.0.1", server.port());
  ASSERT_TRUE(learned.ok()) << learned.status();
  EXPECT_EQ(learned->pem, Read(absl::StrCat(kOurs, "ca.crt")));
  EXPECT_TRUE(std::regex_match(learned->fingerprint,
                               std::regex("[0-9A-F]{2}(:[0-9A-F]{2}){31}")))
      << learned->fingerprint;
  EXPECT_EQ(absl::StrReplaceAll(learned->fingerprint, {{":", ""}}),
            Sha256Of(absl::StrCat(kOurs, "ca.crt")));
  EXPECT_EQ(nanommo::Fingerprint(learned->pem).value_or(""),
            learned->fingerprint);
}

// The connection it learns on closes after its handshake, without a byte on
// it from the client, where a login sends its request. The server's side of
// each handshake succeeded, which a count of zero bytes needs.
TEST(LearnAuthority, SendsNoBytesAfterTheHandshake) {
  Server learning(SendingChain(absl::StrCat(kOurs, "server.crt")));
  ASSERT_TRUE(nanommo::LearnAuthority("127.0.0.1", learning.port()).ok());
  EXPECT_EQ(learning.HeardOnceClosed(1), 0);
  EXPECT_EQ(learning.Shaken(), 1);

  Server logging_in(SendingChain(absl::StrCat(kOurs, "server.crt")));
  absl::StatusOr<asio::ssl::context> ours =
      nanommo::ClientTls(absl::StrCat(kOurs, "ca.crt"));
  ASSERT_TRUE(ours.ok());
  nanommo::protocol::LoginRequest request;
  request.set_password("correct horse");
  EXPECT_FALSE(nanommo::LogIn("127.0.0.1", logging_in.port(), *ours, request,
                              std::chrono::milliseconds(200))
                   .ok());
  EXPECT_GT(logging_in.HeardOnceClosed(1), 0);
  EXPECT_EQ(logging_in.Shaken(), 1);
}

// Learned once, the authority is checked as ours is, with the name too.
TEST(LearnAuthority, ConnectsWithTheAuthorityItLearned) {
  Server server(SendingChain(absl::StrCat(kOurs, "server.crt")));
  absl::StatusOr<nanommo::LearnedAuthority> learned =
      nanommo::LearnAuthority("localhost", server.port());
  ASSERT_TRUE(learned.ok()) << learned.status();
  absl::StatusOr<asio::ssl::context> trusting =
      nanommo::ClientTls(Write("learned.pem", learned->pem));
  asio::ssl::context ours = SendingChain(absl::StrCat(kOurs, "server.crt"));
  absl::StatusOr<asio::ssl::context> server_of_theirs = nanommo::ServerTls(
      absl::StrCat(kTheirs, "server.crt"), absl::StrCat(kTheirs, "server.key"));
  ASSERT_TRUE(trusting.ok() && server_of_theirs.ok());

  EXPECT_EQ(Refusal(ours, *trusting, "localhost"), "");
  EXPECT_TRUE(absl::StrContains(Refusal(ours, *trusting, "192.168.1.20"),
                                "doesn't name 192.168.1.20"));
  EXPECT_TRUE(
      absl::StrContains(Refusal(*server_of_theirs, *trusting, "localhost"),
                        "isn't from the authority we trust"));
}

// An impostor can send our authority after a certificate of its own, which
// would put our fingerprint on the panel, if it weren't checked.
TEST(LearnAuthority, RefusesAChainThatDoesntEndWithTheAuthorityThatSignedIt) {
  const std::string alone = Alone(kOurs);
  Server without(SendingChain(Write("alone.crt", alone)));
  Server twice(SendingChain(Write("twice.crt", alone + alone)));
  Server theirs(SendingChain(
      Write("theirs.crt", alone + Read(absl::StrCat(kTheirs, "ca.crt")))));
  Server impostor(
      SendingChain(Write("impostor.crt",
                         Alone(kTheirs) + Read(absl::StrCat(kOurs, "ca.crt"))),
                   kTheirs));
  Server ours(SendingChain(absl::StrCat(kOurs, "server.crt")));

  EXPECT_TRUE(absl::StrContains(
      nanommo::LearnAuthority("127.0.0.1", without.port()).status().message(),
      "without its authority"));
  EXPECT_TRUE(absl::StrContains(
      nanommo::LearnAuthority("127.0.0.1", twice.port()).status().message(),
      "isn't an authority's"));
  EXPECT_TRUE(absl::StrContains(
      nanommo::LearnAuthority("127.0.0.1", theirs.port()).status().message(),
      "fails a check with the authority it sends"));
  EXPECT_TRUE(absl::StrContains(
      nanommo::LearnAuthority("127.0.0.1", impostor.port()).status().message(),
      "fails a check with the authority it sends"));
  EXPECT_TRUE(nanommo::LearnAuthority("127.0.0.1", ours.port()).ok());
}

// The player trusts the authority that signed the servers' certificate, which
// an authority between them would hide, whether the chain sends the one
// above it or not.
TEST(LearnAuthority, RefusesAChainWithAnAuthorityBetween) {
  const Key above_key = KeyIn(absl::StrCat(kTheirs, "ca.key"));
  const Key between_key = KeyIn(absl::StrCat(kOurs, "ca.key"));
  const Key servers_key = KeyIn(absl::StrCat(kOurs, "server.key"));
  const Certificate above = CertificateIn(absl::StrCat(kTheirs, "ca.crt"));
  ASSERT_TRUE(above_key && between_key && servers_key && above);
  const Certificate between = Signed(between_key.get(), "nanoMMO between",
                                     above.get(), above_key.get(), true);
  const Certificate servers = Signed(servers_key.get(), "nanoMMO servers",
                                     between.get(), between_key.get(), false);
  Server three(
      SendingChain(Write("three.crt", Pem(servers.get()) + Pem(between.get()) +
                                          Pem(above.get()))));
  Server two(SendingChain(
      Write("between.crt", Pem(servers.get()) + Pem(between.get()))));

  EXPECT_TRUE(absl::StrContains(
      nanommo::LearnAuthority("127.0.0.1", three.port()).status().message(),
      "sends 3 certificates"));
  EXPECT_TRUE(absl::StrContains(
      nanommo::LearnAuthority("127.0.0.1", two.port()).status().message(),
      "isn't an authority's"));
}

// A certificate our authority signed for elsewhere.example alone is refused
// at 127.0.0.1, which it doesn't name, while its twin, which names the
// address, is taken.
TEST(LearnAuthority, RefusesACertificateThatDoesntNameTheAddress) {
  Server unnamed(
      SendingChain(OursAt("elsewhere.crt", "DNS:elsewhere.example")));
  Server named(SendingChain(OursAt("here.crt")));

  EXPECT_TRUE(absl::StrContains(
      nanommo::LearnAuthority("127.0.0.1", unnamed.port()).status().message(),
      "doesn't name 127.0.0.1"));
  EXPECT_TRUE(nanommo::LearnAuthority("127.0.0.1", named.port()).ok());
}

// An empty name would turn the certificate's check off, and OpenSSL won't
// check one with a NUL in it, which a login server could send as a world's.
TEST(Tls, RefusesANameItCantCheck) {
  absl::StatusOr<asio::ssl::context> ours =
      nanommo::ClientTls(absl::StrCat(kOurs, "ca.crt"));
  ASSERT_TRUE(ours.ok());
  asio::io_context io;
  nanommo::TlsStream stream(io, *ours);
  EXPECT_FALSE(nanommo::ExpectName(stream, "").ok());
  EXPECT_FALSE(
      nanommo::ExpectName(stream, std::string("evil.example\0localhost", 22))
          .ok());
  EXPECT_FALSE(
      nanommo::ExpectName(stream, std::string("127.0.0.1\0x", 11)).ok());
  EXPECT_TRUE(nanommo::ExpectName(stream, "localhost").ok());

  Server server(SendingChain(absl::StrCat(kOurs, "server.crt")));
  EXPECT_FALSE(nanommo::LearnAuthority("", server.port()).ok());
}

// A login tells another authority, which the player decides on, from a name
// the certificate lacks, which the server's owner puts right, here a
// certificate of ours for elsewhere.example at 127.0.0.1.
TEST(LogIn, TellsAnotherAuthorityFromANameTheCertificateLacks) {
  Server server(SendingChain(absl::StrCat(kOurs, "server.crt")));
  Server unnamed(
      SendingChain(OursAt("elsewhere-login.crt", "DNS:elsewhere.example")));
  absl::StatusOr<asio::ssl::context> ours =
      nanommo::ClientTls(absl::StrCat(kOurs, "ca.crt"));
  absl::StatusOr<asio::ssl::context> theirs =
      nanommo::ClientTls(absl::StrCat(kTheirs, "ca.crt"));
  ASSERT_TRUE(ours.ok() && theirs.ok());

  EXPECT_TRUE(absl::IsUnauthenticated(
      nanommo::LogIn("127.0.0.1", server.port(), *theirs, {}).status()));
  const absl::Status lacking =
      nanommo::LogIn("127.0.0.1", unnamed.port(), *ours, {}).status();
  EXPECT_TRUE(absl::IsUnavailable(lacking)) << lacking;
  EXPECT_TRUE(absl::StrContains(lacking.message(), "doesn't name 127.0.0.1"))
      << lacking;
}

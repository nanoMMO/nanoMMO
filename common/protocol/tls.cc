#include "common/protocol/tls.h"

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>
#include <openssl/x509v3.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/escaping.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/str_join.h"
#include "absl/time/time.h"
#include "asio/connect.hpp"
#include "asio/io_context.hpp"
#include "asio/ip/address.hpp"
#include "asio/ssl/stream_base.hpp"
#include "asio/ssl/verify_mode.hpp"

namespace nanommo {

namespace {

absl::Status LoadError(const std::string& path, const std::error_code& error) {
  return absl::FailedPreconditionError(
      absl::StrCat("couldn't load ", path, ": ", error.message(),
                   ". scripts/certificates.sh makes them."));
}

// Has a check of a certificate expect host on it, a name or an address. An
// empty name would turn the check off, and OpenSSL sets no name with a NUL in
// it, so neither is taken.
absl::Status ExpectNameIn(X509_VERIFY_PARAM* check, const std::string& host) {
  std::error_code not_an_address;
  asio::ip::make_address(host, not_an_address);
  const bool set =
      !host.empty() && host.find('\0') == std::string::npos &&
      (not_an_address
           ? X509_VERIFY_PARAM_set1_host(check, host.c_str(), host.size())
           : X509_VERIFY_PARAM_set1_ip_asc(check, host.c_str())) == 1;
  if (!set) {
    return absl::InvalidArgumentError(
        absl::StrCat("a certificate can't be checked for the name \"",
                     absl::CHexEscape(host), "\""));
  }
  return absl::OkStatus();
}

bool FromAnotherAuthority(int64_t result) {
  switch (result) {
    // The authorities scripts/certificates.sh makes all have the same name,
    // so another one's certificate fails on its signature.
    case X509_V_ERR_CERT_SIGNATURE_FAILURE:
    case X509_V_ERR_UNABLE_TO_GET_ISSUER_CERT_LOCALLY:
    case X509_V_ERR_SELF_SIGNED_CERT_IN_CHAIN:
    case X509_V_ERR_DEPTH_ZERO_SELF_SIGNED_CERT:
      return true;
    default:
      return false;
  }
}

// What a check of host's certificate found, for what the server's owner can
// put right.
std::optional<std::string> Explain(int64_t result, const std::string& host) {
  switch (result) {
    case X509_V_ERR_HOSTNAME_MISMATCH:
    case X509_V_ERR_IP_ADDRESS_MISMATCH:
      return absl::StrCat("its certificate doesn't name ", host,
                          ". On the server, make it again with "
                          "scripts/certificates.sh tls ",
                          host, ", and start the servers again");
    case X509_V_ERR_CERT_HAS_EXPIRED:
      return "its certificate has expired. On the server, make new ones with "
             "scripts/certificates.sh";
    default:
      return std::nullopt;
  }
}

// The SHA-256 of a certificate, in pairs of hexadecimal digits between
// colons.
absl::StatusOr<std::string> FingerprintOf(X509* certificate) {
  std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
  unsigned int size = 0;
  if (X509_digest(certificate, EVP_sha256(), digest.data(), &size) != 1) {
    return absl::InternalError("couldn't take the authority's fingerprint");
  }
  std::vector<std::string> pairs;
  pairs.reserve(size);
  for (unsigned int i = 0; i < size; ++i) {
    pairs.push_back(absl::StrFormat("%02X", digest[i]));
  }
  return absl::StrJoin(pairs, ":");
}

// The file NANOMMO_TLS_CA names, when the authority in it is the one the
// stream checks the server with, which a download names in place of the
// authorities folder.
[[maybe_unused]] std::optional<std::string> CheckedWithVariable(
    TlsStream& stream) {
  const char* variable = std::getenv("NANOMMO_TLS_CA");
  if (variable == nullptr) {
    return std::nullopt;
  }
  std::ifstream in(variable, std::ios::binary);
  const std::string pem{std::istreambuf_iterator<char>(in),
                        std::istreambuf_iterator<char>()};
  const absl::StatusOr<std::string> named = Fingerprint(pem);
  STACK_OF(X509_OBJECT)* trusted = X509_STORE_get0_objects(
      SSL_CTX_get_cert_store(SSL_get_SSL_CTX(stream.native_handle())));
  for (int i = 0; named.ok() && i < sk_X509_OBJECT_num(trusted); ++i) {
    X509* certificate = X509_OBJECT_get0_X509(sk_X509_OBJECT_value(trusted, i));
    if (certificate != nullptr &&
        FingerprintOf(certificate).value_or("") == *named) {
      return variable;
    }
  }
  return std::nullopt;
}

// The authority at the end of the chain a server sent, once it's checked
// that the chain is the servers' certificate, which names host, and the
// authority that signed it.
absl::StatusOr<LearnedAuthority> AuthorityOf(STACK_OF(X509) * chain,
                                             const std::string& host) {
  const int length = chain == nullptr ? 0 : sk_X509_num(chain);
  if (length < 2) {
    return absl::FailedPreconditionError(
        "the server sends its certificate without its authority. On the "
        "server, run scripts/certificates.sh again, and start the servers "
        "again");
  }
  // The player trusts the authority that signed the servers' certificate,
  // which one between them would hide.
  if (length > 2) {
    return absl::FailedPreconditionError(
        absl::StrCat("the server sends ", length,
                     " certificates, where a client learns from two, the "
                     "servers' and their authority's"));
  }
  X509* first = sk_X509_value(chain, 0);
  X509* last = sk_X509_value(chain, 1);
  // An authority, which may sign certificates, and signed its own.
  if (X509_check_ca(last) != 1 || X509_self_signed(last, 1) != 1) {
    return absl::FailedPreconditionError(
        "the last certificate the server sends isn't an authority's");
  }
  // The check a client that trusts the authority, and no other, makes, with
  // the authority as the one issuer it can find.
  const std::unique_ptr<X509_STORE, decltype(&X509_STORE_free)> trusted(
      X509_STORE_new(), X509_STORE_free);
  const std::unique_ptr<X509_STORE_CTX, decltype(&X509_STORE_CTX_free)> check(
      X509_STORE_CTX_new(), X509_STORE_CTX_free);
  if (!trusted || !check || X509_STORE_add_cert(trusted.get(), last) != 1 ||
      X509_STORE_CTX_init(check.get(), trusted.get(), first, nullptr) != 1) {
    return absl::InternalError("couldn't check the server's certificate");
  }
  X509_STORE_CTX_set_purpose(check.get(), X509_PURPOSE_SSL_SERVER);
  const absl::Status expected =
      ExpectNameIn(X509_STORE_CTX_get0_param(check.get()), host);
  if (!expected.ok()) {
    return expected;
  }
  if (X509_verify_cert(check.get()) != 1) {
    const int result = X509_STORE_CTX_get_error(check.get());
    return absl::FailedPreconditionError(
        Explain(result, host)
            .value_or(absl::StrCat(
                "its certificate fails a check with the authority it "
                "sends (",
                X509_verify_cert_error_string(result), ")")));
  }

  LearnedAuthority learned;
  const std::unique_ptr<BIO, decltype(&BIO_free)> pem(BIO_new(BIO_s_mem()),
                                                      BIO_free);
  if (!pem || PEM_write_bio_X509(pem.get(), last) != 1) {
    return absl::InternalError("couldn't write the authority's certificate");
  }
  char* text = nullptr;
  const auto bytes = BIO_get_mem_data(pem.get(), &text);
  if (bytes <= 0) {
    return absl::InternalError("couldn't write the authority's certificate");
  }
  learned.pem.assign(text, bytes);
  absl::StatusOr<std::string> fingerprint = FingerprintOf(last);
  if (!fingerprint.ok()) {
    return fingerprint.status();
  }
  learned.fingerprint = *std::move(fingerprint);
  return learned;
}

}  // namespace

absl::StatusOr<asio::ssl::context> ServerTls(const std::string& certificate,
                                             const std::string& key) {
  asio::ssl::context tls(asio::ssl::context::tlsv13_server);
  std::error_code error;
  tls.use_certificate_chain_file(certificate, error);
  if (error) {
    return LoadError(certificate, error);
  }
  tls.use_private_key_file(key, asio::ssl::context::pem, error);
  if (error) {
    return LoadError(key, error);
  }
  return tls;
}

absl::StatusOr<asio::ssl::context> ClientTls(const std::string& authority) {
  asio::ssl::context tls(asio::ssl::context::tlsv13_client);
  std::error_code error;
  tls.load_verify_file(authority, error);
  if (error) {
    return LoadError(authority, error);
  }
  tls.set_verify_mode(asio::ssl::verify_peer);
  return tls;
}

absl::Status ExpectName(TlsStream& stream, const std::string& host) {
  // OpenSSL checks the name itself, and keeps why it failed for us to read.
  return ExpectNameIn(SSL_get0_param(stream.native_handle()), host);
}

std::string HandshakeError(TlsStream& stream, const std::string& host,
                           const std::error_code& error) {
  if (AnotherAuthority(stream)) {
#ifdef NANOMMO_PACKAGE
    // A download trusts the authority its player compared for the address,
    // or the one in NANOMMO_TLS_CA, and a tls/ca.crt in the folder it starts
    // in doesn't count.
    if (const std::optional<std::string> variable =
            CheckedWithVariable(stream)) {
      return absl::StrCat("its certificate isn't from the authority in ",
                          *variable,
                          ", which NANOMMO_TLS_CA names. Ask the servers' "
                          "owner whether its fingerprint changed");
    }
    return "its certificate isn't from the authority trusted for these "
           "servers, which is in the authorities folder beside the settings. "
           "Ask their owner whether its fingerprint changed";
#else
    return "its certificate isn't from the authority we trust. Copy the "
           "server's tls/ca.crt here, or set NANOMMO_TLS_CA to where it is";
#endif
  }
  return Explain(SSL_get_verify_result(stream.native_handle()), host)
      .value_or(error.message());
}

bool AnotherAuthority(TlsStream& stream) {
  return FromAnotherAuthority(SSL_get_verify_result(stream.native_handle()));
}

absl::StatusOr<std::string> Fingerprint(const std::string& pem) {
  const std::unique_ptr<BIO, decltype(&BIO_free)> in(
      BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
  const std::unique_ptr<X509, decltype(&X509_free)> certificate(
      in ? PEM_read_bio_X509(in.get(), nullptr, nullptr, nullptr) : nullptr,
      X509_free);
  if (!certificate) {
    return absl::DataLossError("it holds no certificate");
  }
  return FingerprintOf(certificate.get());
}

absl::StatusOr<LearnedAuthority> LearnAuthority(
    const std::string& host, uint16_t port,
    std::chrono::milliseconds deadline) {
  // Without an authority yet, the handshake checks that the server holds the
  // key of the certificate it sends, AuthorityOf checks the signatures, dates
  // and name after, and the connection closes before a login goes on it.
  asio::ssl::context tls(asio::ssl::context::tlsv13_client);
  tls.set_verify_mode(asio::ssl::verify_none);
  asio::io_context io;
  TlsStream stream(io, tls);
  asio::ip::tcp::resolver resolver(io);
  std::optional<std::error_code> shaken;
  // On IPv4 alone, as LogIn looks the servers up.
  resolver.async_resolve(
      asio::ip::tcp::v4(), host, std::to_string(port),
      [&](std::error_code error,
          const asio::ip::tcp::resolver::results_type& endpoints) {
        if (error) {
          shaken = error;
          return;
        }
        asio::async_connect(
            stream.lowest_layer(), endpoints,
            [&](std::error_code error, const asio::ip::tcp::endpoint&) {
              if (error) {
                shaken = error;
                return;
              }
              stream.async_handshake(
                  asio::ssl::stream_base::client,
                  [&](std::error_code error) { shaken = error; });
            });
      });
  io.run_for(deadline);
  if (!shaken) {
    return absl::DeadlineExceededError(
        absl::StrCat("the login server didn't answer within ",
                     absl::FormatDuration(absl::FromChrono(deadline))));
  }
  if (*shaken) {
    return absl::UnavailableError(
        absl::StrCat("couldn't reach the login server: ", shaken->message()));
  }
  return AuthorityOf(SSL_get_peer_cert_chain(stream.native_handle()), host);
}

}  // namespace nanommo

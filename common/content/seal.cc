#include "common/content/seal.h"

#include <openssl/evp.h>
#include <openssl/rand.h>

#include <memory>
#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

namespace {

constexpr int kNonce = 12;
constexpr int kTag = 16;

using Cipher = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

unsigned char* Bytes(std::string& text) {
  return reinterpret_cast<unsigned char*>(text.data());
}

const unsigned char* Bytes(std::string_view text) {
  return reinterpret_cast<const unsigned char*>(text.data());
}

}  // namespace

absl::StatusOr<std::string> Seal(std::string_view plain,
                                 const ContentKey& key) {
  std::string sealed(kNonce + plain.size() + kTag, '\0');
  unsigned char* nonce = Bytes(sealed);
  unsigned char* text = nonce + kNonce;
  unsigned char* tag = text + plain.size();
  const Cipher cipher(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
  int size = 0;
  if (RAND_bytes(nonce, kNonce) != 1 || cipher == nullptr ||
      EVP_EncryptInit_ex(cipher.get(), EVP_aes_256_gcm(), nullptr, key.data(),
                         nonce) != 1 ||
      EVP_EncryptUpdate(cipher.get(), text, &size, Bytes(plain),
                        static_cast<int>(plain.size())) != 1 ||
      EVP_EncryptFinal_ex(cipher.get(), text + size, &size) != 1 ||
      EVP_CIPHER_CTX_ctrl(cipher.get(), EVP_CTRL_GCM_GET_TAG, kTag, tag) != 1) {
    return absl::InternalError("OpenSSL couldn't seal it");
  }
  return sealed;
}

absl::StatusOr<std::string> Unseal(std::string_view sealed,
                                   const ContentKey& key) {
  if (sealed.size() < kNonce + kTag) {
    return absl::InvalidArgumentError("it's too short to be sealed");
  }
  const std::string_view nonce = sealed.substr(0, kNonce);
  const std::string_view text =
      sealed.substr(kNonce, sealed.size() - kNonce - kTag);
  std::string tag(sealed.substr(sealed.size() - kTag));
  std::string plain(text.size(), '\0');
  const Cipher cipher(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
  int size = 0;
  if (cipher == nullptr ||
      EVP_DecryptInit_ex(cipher.get(), EVP_aes_256_gcm(), nullptr, key.data(),
                         Bytes(nonce)) != 1 ||
      EVP_DecryptUpdate(cipher.get(), Bytes(plain), &size, Bytes(text),
                        static_cast<int>(text.size())) != 1 ||
      EVP_CIPHER_CTX_ctrl(cipher.get(), EVP_CTRL_GCM_SET_TAG, kTag,
                          tag.data()) != 1 ||
      EVP_DecryptFinal_ex(cipher.get(), Bytes(plain) + size, &size) != 1) {
    return absl::InvalidArgumentError(
        "it doesn't open with this key, or it was changed");
  }
  return plain;
}

}  // namespace nanommo

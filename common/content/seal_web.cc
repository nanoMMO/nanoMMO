#include <emscripten.h>

#include <cstddef>
#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "common/content/seal.h"

EM_ASYNC_JS(int, nanommo_crypt,
            (int sealing, const unsigned char* key, const char* input, int size,
             char* output),
            {
              const subtle = globalThis.crypto && globalThis.crypto.subtle;
              if (!subtle) {
                return -2;
              }
              try {
                const aes = await subtle.importKey(
                    "raw", HEAPU8.slice(key, key + 32), "AES-GCM", false,
                    [ "encrypt", "decrypt" ]);
                let result;
                if (sealing) {
                  const nonce =
                      globalThis.crypto.getRandomValues(new Uint8Array(12));
                  const sealed =
                      await subtle.encrypt({name : "AES-GCM", iv : nonce}, aes,
                                           HEAPU8.slice(input, input + size));
                  result = new Uint8Array(12 + sealed.byteLength);
                  result.set(nonce);
                  result.set(new Uint8Array(sealed), 12);
                } else {
                  result = new Uint8Array(await subtle.decrypt(
                      {name : "AES-GCM", iv : HEAPU8.slice(input, input + 12)},
                      aes, HEAPU8.slice(input + 12, input + size)));
                }
                HEAPU8.set(result, output);
                return result.length;
              } catch (error) {
                return -1;
              }
            });

namespace nanommo {

namespace {

constexpr size_t kOverhead = 28;

absl::StatusOr<std::string> Crypt(bool sealing, std::string_view input,
                                  const ContentKey& key) {
  std::string output(input.size() + kOverhead, '\0');
  const int size = nanommo_crypt(sealing, key.data(), input.data(),
                                 static_cast<int>(input.size()), output.data());
  if (size == -2) {
    return absl::UnavailableError(
        "the page has no Web Crypto, which takes https or localhost");
  }
  if (size < 0) {
    return absl::InvalidArgumentError(
        sealing ? "the browser couldn't seal it"
                : "it doesn't open with this key, or it was changed");
  }
  output.resize(size);
  return output;
}

}  // namespace

absl::StatusOr<std::string> Seal(std::string_view plain,
                                 const ContentKey& key) {
  return Crypt(true, plain, key);
}

absl::StatusOr<std::string> Unseal(std::string_view sealed,
                                   const ContentKey& key) {
  return Crypt(false, sealed, key);
}

}  // namespace nanommo

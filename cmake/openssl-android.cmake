# OpenSSL for Android, which has none for apps to link. The client's TLS is
# OpenSSL's, through asio, so this builds the long-term release's two
# libraries with the NDK, static, and gives them the names
# find_package(OpenSSL) gives on a computer. It takes Perl and make.
include(ExternalProject)
include(ProcessorCount)
ProcessorCount(cores)

# OpenSSL's Configure has names of its own for Android's ABIs.
if(ANDROID_ABI STREQUAL "arm64-v8a")
  set(openssl_target android-arm64)
elseif(ANDROID_ABI STREQUAL "x86_64")
  set(openssl_target android-x86_64)
else()
  message(FATAL_ERROR "OpenSSL has no target here for ${ANDROID_ABI}")
endif()

# Configure finds the NDK's compiler by ANDROID_NDK_ROOT and on the PATH.
# OpenSSL writes the folders it's configured for into its library, which
# would put this machine's in the client. It's configured for /usr/local, its
# own default, and DESTDIR installs it under the build's folder.
set(openssl_install ${CMAKE_BINARY_DIR}/openssl)
set(openssl_prefix ${openssl_install}/usr/local)
set(openssl_env ${CMAKE_COMMAND} -E env
  ANDROID_NDK_ROOT=${ANDROID_NDK}
  PATH=${ANDROID_TOOLCHAIN_ROOT}/bin:$ENV{PATH}
)
ExternalProject_Add(openssl
  URL https://github.com/openssl/openssl/releases/download/openssl-3.5.10/openssl-3.5.10.tar.gz
  URL_HASH SHA256=809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
  CONFIGURE_COMMAND ${openssl_env} perl <SOURCE_DIR>/Configure ${openssl_target}
    -D__ANDROID_API__=${ANDROID_PLATFORM_LEVEL} no-shared no-tests no-apps
    --prefix=/usr/local --libdir=lib
  BUILD_COMMAND ${openssl_env} make -j${cores} build_libs
  INSTALL_COMMAND ${openssl_env} make install_dev DESTDIR=${openssl_install}
  BUILD_BYPRODUCTS ${openssl_prefix}/lib/libssl.a ${openssl_prefix}/lib/libcrypto.a
  # Its thousands of lines go to files in the build folder, and show if a step
  # fails.
  LOG_CONFIGURE ON
  LOG_BUILD ON
  LOG_INSTALL ON
  LOG_OUTPUT_ON_FAILURE ON
)

# CMake checks that a target's include folder is there as it configures, which
# is before OpenSSL has been built into it.
file(MAKE_DIRECTORY ${openssl_prefix}/include)
add_library(OpenSSL::Crypto STATIC IMPORTED)
set_target_properties(OpenSSL::Crypto PROPERTIES
  IMPORTED_LOCATION ${openssl_prefix}/lib/libcrypto.a
  INTERFACE_INCLUDE_DIRECTORIES ${openssl_prefix}/include
)
add_dependencies(OpenSSL::Crypto openssl)
add_library(OpenSSL::SSL STATIC IMPORTED)
set_target_properties(OpenSSL::SSL PROPERTIES
  IMPORTED_LOCATION ${openssl_prefix}/lib/libssl.a
  INTERFACE_INCLUDE_DIRECTORIES ${openssl_prefix}/include
  INTERFACE_LINK_LIBRARIES OpenSSL::Crypto
)
add_dependencies(OpenSSL::SSL openssl)

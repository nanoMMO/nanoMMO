# The APK, made with the SDK's build tools a step at a time, without Gradle,
# as there's no Java to compile. The SDK is at ANDROID_HOME.
set(NANOMMO_ANDROID_SDK "$ENV{ANDROID_HOME}" CACHE PATH "The Android SDK")
set(NANOMMO_ANDROID_BUILD_TOOLS 36.0.0 CACHE STRING
  "The SDK's build tools the APK is made with")
set(NANOMMO_ANDROID_TARGET 36 CACHE STRING
  "The API level the APK is made against, from the SDK's platforms")
set(tools ${NANOMMO_ANDROID_SDK}/build-tools/${NANOMMO_ANDROID_BUILD_TOOLS})
set(android_jar
  ${NANOMMO_ANDROID_SDK}/platforms/android-${NANOMMO_ANDROID_TARGET}/android.jar)
if(NOT EXISTS ${tools}/aapt2 OR NOT EXISTS ${android_jar})
  message(FATAL_ERROR "The APK takes the SDK's build tools "
    "${NANOMMO_ANDROID_BUILD_TOOLS} and its platform "
    "android-${NANOMMO_ANDROID_TARGET}, which aren't under ANDROID_HOME, "
    "\"${NANOMMO_ANDROID_SDK}\"")
endif()

# Android wants a whole number that goes up with each version, beside the
# version's name.
math(EXPR version_code "${PROJECT_VERSION_MAJOR} * 1000000
  + ${PROJECT_VERSION_MINOR} * 1000 + ${PROJECT_VERSION_PATCH}")
set(apk ${CMAKE_BINARY_DIR}/apk)
configure_file(AndroidManifest.xml.in ${apk}/AndroidManifest.xml @ONLY)

# Android's debug key, which signs an APK for an emulator, or for a phone with
# its developer options on. It's the one Android Studio makes, and it's made
# here where there's none yet.
set(keystore $ENV{HOME}/.android/debug.keystore)
if(NOT EXISTS ${keystore})
  file(MAKE_DIRECTORY $ENV{HOME}/.android)
  execute_process(
    COMMAND keytool -genkeypair -keystore ${keystore} -storepass android
      -keypass android -alias androiddebugkey -keyalg RSA -keysize 2048
      -validity 10000 -dname "CN=Android Debug,O=Android,C=US"
    COMMAND_ERROR_IS_FATAL ANY
  )
endif()

# The client's files go in as assets, at the paths it reads them by, without
# the music and the recordings, whose licences don't let us hand them out. The
# authority's certificate goes with them when the repository has one, as the
# client trusts the servers by it, and its key stays behind. The library goes
# in under its ABI, where Android looks for it, without the debugging
# information the NDK's toolchain always compiles in, which is nine tenths of
# it. aapt2 packs the manifest, the theme and the assets, zipalign lines the
# files up, and apksigner signs the result.
#
# It's made again on each build, which takes seconds, so that it has the
# certificate as it is now.
set(assets "")
foreach(folder content fonts po monsters weapons trees)
  list(APPEND assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${folder} ${apk}/assets/${folder})
endforeach()
set(authority ${PROJECT_SOURCE_DIR}/tls/ca.crt)
add_custom_target(nanommo_apk ALL
  COMMAND ${CMAKE_COMMAND} -E rm -rf ${apk}/assets ${apk}/lib
  ${assets}
  COMMAND sh -c "if [ -f '${authority}' ]; then mkdir -p '${apk}/assets/tls' && cp '${authority}' '${apk}/assets/tls/'; else echo 'nanommo_apk: no tls/ca.crt, so this APK learns the authority of a server its player trusts'; fi"
  COMMAND ${CMAKE_COMMAND} -E make_directory ${apk}/lib/${ANDROID_ABI}
  COMMAND ${CMAKE_STRIP} --strip-unneeded
    -o ${apk}/lib/${ANDROID_ABI}/libmain.so $<TARGET_FILE:nanommo_client>
  COMMAND ${tools}/aapt2 compile --dir ${CMAKE_CURRENT_SOURCE_DIR}/res
    -o ${apk}/res.zip
  COMMAND ${tools}/aapt2 link -o ${apk}/unaligned.apk
    --manifest ${apk}/AndroidManifest.xml -I ${android_jar} -A ${apk}/assets
    ${apk}/res.zip
  COMMAND ${CMAKE_COMMAND} -E chdir ${apk} zip -q -r unaligned.apk lib
  COMMAND ${tools}/zipalign -f 4 ${apk}/unaligned.apk ${apk}/aligned.apk
  # Java warns in four lines with each build that apksigner loads native code,
  # and -J hands Java the option that says it may.
  COMMAND ${tools}/apksigner -J-enable-native-access=ALL-UNNAMED sign
    --ks ${keystore} --ks-pass pass:android
    --out ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/nanommo.apk ${apk}/aligned.apk
  BYPRODUCTS ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/nanommo.apk
  COMMENT "Packing and signing bin/nanommo.apk"
  VERBATIM
)
add_dependencies(nanommo_apk nanommo_client nanommo_client_assets)

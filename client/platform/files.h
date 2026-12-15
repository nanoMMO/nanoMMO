#ifndef NANOMMO_CLIENT_PLATFORM_FILES_H_
#define NANOMMO_CLIENT_PLATFORM_FILES_H_

#include <string>

namespace nanommo {

/// The client files' folder, ending in a slash, which a file name follows. It's
/// the program's folder on a computer or in a page, and empty on Android, where
/// raylib's fopen reads APK assets by paths from their top.
std::string AppFolder();

/// Whether the file can be read, found out by opening it. Android's access(),
/// which raylib's FileExists asks, sees no file inside an APK.
bool Readable(const std::string& path);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_FILES_H_

#ifndef NANOMMO_CLIENT_FILES_H_
#define NANOMMO_CLIENT_FILES_H_

#include <string>

namespace nanommo {

/// The folder the client's files are in, with its slash at the end, so that a
/// file's path is this and then its name. On a computer and in a page it's the
/// program's own folder. On Android it's empty, as the files are the APK's
/// assets, which raylib's fopen reads by a path that starts at their top.
std::string AppFolder();

/// Whether the file can be read, found out by opening it. Android's access(),
/// which raylib's FileExists asks, sees no file inside an APK.
bool Readable(const std::string& path);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FILES_H_

#ifndef NANOMMO_CLIENT_PLATFORM_PAGE_STORAGE_H_
#define NANOMMO_CLIENT_PLATFORM_PAGE_STORAGE_H_

#include <string>

namespace nanommo {

/// Files of a page last until it's closed. These two keep one in localStorage
/// between visits, and do nothing outside a browser.
///
/// ```
///   localStorage --RestoreFile()--> file --> LoadSettings()
///   localStorage <---KeepFile()---- file <-- SaveSettings()
/// ```
///
/// A browser that refuses storage to a page, or to the page in a frame of
/// another site, leaves the file as it is.
void RestoreFile(const std::string& path);
void KeepFile(const std::string& path);

/// Whether the last visit ended without the page being closed or hidden, as
/// when the browser ran out of memory. Watches this visit from the call on.
/// False outside a browser.
bool CrashedLastTime();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_PAGE_STORAGE_H_

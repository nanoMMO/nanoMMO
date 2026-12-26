# Patches to fetched libraries

These are fixes to libraries that CMake fetches as the build configures, which their newest releases
don't have yet. CMake applies each one as it unpacks its library, with the `PATCH_COMMAND` of the
library's `FetchContent_Declare` in the top `CMakeLists.txt`, with the system's `patch`, or Git for
Windows' on Windows.

| Patch | Library | What breaks without it |
|---|---|---|
| `raylib-webgl-bone-matrices.patch` | raylib 6.2 | raylib passes the bone matrices to WebGL untransposed, so in a browser the people turn into tall spindles |
| `raylib-cursor-points.patch` | GLFW, in raylib 6.2 | On macOS GLFW draws one pixel of a cursor per point, which doubles the size of the mouse pointer and blurs it on a Retina screen |
| `rlimgui-android-display.patch` | rlImGui at 5c17e70 | raylib reports a 0 by 0 monitor on Android, which breaks the size and scale of the interface |
| `mujoco-static.patch` | MuJoCo 4.1.0 | MuJoCo builds as a shared library and installs itself, while the spider needs it linked into the client on each platform |
| `civetweb-stop-flag.patch` | civetweb 1.16, in prometheus-cpp 1.3.0 | A data race on the flag that stops its threads, which ThreadSanitizer reports in CI's sanitize job (civetweb's own fix, a87a7aaffd, on its main branch since April 2025) |

A patch goes once a release of its library has the fix. Move the library's `URL` and `URL_HASH` to
that release, delete the patch and its `PATCH_COMMAND`, and remove its row here.

A library that's been fetched keeps its sources in `build*/_deps`, already patched. After a patch
changes, delete that library's folders there, such as `build/_deps/raylib-*`, and configure again,
which fetches and patches it afresh. [Style and checks](../../docs/checks.md#patched-libraries) has
more.

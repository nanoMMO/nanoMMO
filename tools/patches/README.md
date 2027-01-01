# Patches to fetched libraries

These are fixes to libraries that CMake fetches as the build configures, which their newest releases
don't have yet. CMake applies them as it unpacks a library, with `apply.cmake` in the `PATCH_COMMAND` of
the library's `FetchContent_Declare` in the top `CMakeLists.txt`, with the system's `patch`, or Git for
Windows' on Windows.

| Patch | Library | What breaks without it |
|---|---|---|
| `raylib-webgl-bone-matrices.patch` | raylib 6.2 | raylib passes the bone matrices to WebGL untransposed, so in a browser the people turn into tall spindles |
| `raylib-web-density.patch` | raylib 6.2 | On a dense screen raylib draws into a quarter of the canvas of a page with `FLAG_WINDOW_HIGHDPI`, and without the flag it draws one pixel per point, which is blurry |
| `raylib-cursor-points.patch` | GLFW, in raylib 6.2 | On macOS GLFW draws one pixel of a cursor per point, which doubles the size of the mouse pointer and blurs it on a Retina screen |
| `raylib-empty-batches.patch` | raylib 6.2 | A flush without vertices moves on to the next vertex buffer, so the ring of `Window` comes round within a frame and the game waits for the GPU |
| `rlimgui-android-display.patch` | rlImGui at 5c17e70 | raylib reports a 0 by 0 monitor on Android, which breaks the size and scale of the interface |
| `rlimgui-web-density.patch` | rlImGui at 5c17e70 | rlImGui takes one pixel per point in a browser, so on a dense screen the interface is cut to a quarter of the page and its letters are blurry |
| `mujoco-static.patch` | MuJoCo 4.2.0 | MuJoCo builds as a shared library and installs its files, while the tools of `machine-learning/` link it as a static one |
| `civetweb-stop-flag.patch` | civetweb 1.16, in prometheus-cpp 1.3.0 | A data race on the flag that stops its threads, which ThreadSanitizer reports in CI's sanitize job (civetweb's fix, a87a7aaffd, on its main branch since April 2025) |

A patch goes once a release of its library has the fix. Move the library's `URL` and `URL_HASH` to
that release, delete the patch and its `PATCH_COMMAND`, and remove its row here.

A library that's been fetched keeps its sources in `build*/_deps`, already patched. A new patch in the
list goes in as CMake configures again, since `apply.cmake` takes the patches of the library off and puts
the whole list on. After a patch changes or goes, delete that library's folders there, such as
`build/_deps/raylib-*`, and configure again, which fetches and patches it afresh.

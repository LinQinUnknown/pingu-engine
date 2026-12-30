# Runtime regressions

Use the engine's normal toolchain and add `-DBUILD_TESTING=ON` at configure time. For a Linux machine with OpenGL 3.3, Xvfb and xauth:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DPINGU_GL_TESTS=ON
cmake --build build --parallel 4
ctest --test-dir build -C Debug -L cpu --output-on-failure --no-tests=error
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a ctest --test-dir build -C Debug -L gl --output-on-failure --no-tests=error
```

On Windows use the existing vcpkg configuration with BUILD_TESTING enabled. Run the CPU command above with the chosen configuration. Enable PINGU_GL_TESTS on a desktop with a suitable driver and run the GL command without Xvfb. See the regression artifacts in Actions for JUnit reports.

Each case runs in its own process and writable directory. Tests use the same object files as the executable. CHECK throws in Debug and Release. The test binary stays outside the release artifacts. RegressionAccess reads private state without changing the engine API.

| Area | Tested | Remaining |
|---|---|---|
| CPU | Collision direction, coincident centers, camera matrices, translated frustum, geometry indices, random bounds, particle wrapping and expiry | Hierarchy, conservative bounds, interactive input (#1, #30, #36) |
| Files and scripting | Binary reads and errors, XML load and reset, missing scene startup, Lua demo calls, PNG decoding | Full scene validation, reload, Lua errors (#31, #33) |
| GL | Buffer lifetime, cull state, GLSL failure paths, Phong pixel samples, OBJ import, mipmap upload, particle reuse, ImGui frame | Texture ownership and materials, transparency, GPU leak checks (#28, #29, #32, #35, #37) |

Linux CI uses software rendering. Windows CI runs CPU cases and separately checks DLL loading. The existing compatibility jobs still test packaged outputs. Full interactive scenes, native GPU drivers, performance and leak detection need additional coverage. Related work in #12 and #18.

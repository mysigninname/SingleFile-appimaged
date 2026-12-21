# SingleFile Desktop: Qt GUI and WebEngine

A native C++/Qt Widgets browser with Qt WebEngine's bundled Chromium, SingleFile
page saving, and a system tray menu. Electron has been removed. No installed
browser, Node.js, Python, Qt installation, or extension is needed at runtime.
The existing browser extension is built separately.

## Build

Build on native x86_64 or aarch64 Debian/Ubuntu Linux. Install the compiler,
CMake, Qt development packages and deployment prerequisites:

```sh
sudo apt-get install build-essential cmake qt6-base-dev qt6-webengine-dev \
  qt6-webchannel-dev qt6-wayland fonts-dejavu-core curl binutils
cmake -S desktop -B desktop/build -DCMAKE_BUILD_TYPE=Release
cmake --build desktop/build --parallel 2
./desktop/build/singlefile
```

To create the AppImage, install Node.js 26 and run:

```sh
node desktop/build-appimage.cjs
./desktop/dist/SingleFile-Qt-1.0.3-x86_64.AppImage
```

No npm dependencies are required. The npm scripts are convenience wrappers for
CMake, CTest, and the packaging script.

The build downloads checksum-verified sharun 0.8.1, appimagetool, and the type2
runtime. It packages Qt libraries, X11/Wayland and TLS plugins, WebEngine's
helper process, resources, locales, and fallback fonts. AppRun is sharun itself,
with `.app` selecting the bundled native `singlefile` executable.

The AppImage uses the host's Wayland client, server, cursor, and EGL libraries
instead of bundling them: system Mesa graphics drivers need a matching Wayland
ABI. Those libraries must be installed even on X11 desktops (on Debian/Ubuntu:
`libwayland-client0 libwayland-server0 libwayland-cursor0 libwayland-egl1`).
The host Wayland version must satisfy the Qt and WebEngine binaries used to
build the image. As with other GPU-dependent AppImages, compatibility with every
host graphics driver and C runtime cannot be guaranteed.

The continuous AppImage tool releases are checksum-pinned. If an upstream asset
is replaced, the build deliberately fails until its checksum is reviewed.
Build on the oldest distribution you intend to support, using a maintained
Qt WebEngine release with current Chromium security updates. Bundling libraries
does not eliminate kernel, GPU, or display-server compatibility requirements.

## Use

Enter an HTTP(S) URL, browse normally, and click **Save page** (or Ctrl+S / Ctrl+Shift+Y).
Choose an HTML output file. Supported images, styles, and resources are embedded;
page scripts are blocked in the saved archive by default. Files are written atomically,
and the status bar reports save errors and the destination path.

Browser cookies and login sessions persist in Qt's per-user profile outside the
read-only AppImage. Capture resource requests use a cookie jar synchronized
from that browser profile.

**File > Capture options** (also in the tray menu) controls hidden-element and
unused-resource removal, alternative resources, script/audio/video blocking,
HTML compression, and deferred content loading. Settings persist between runs;
Restore defaults returns them to the previous desktop capture behavior. Saved
pages can execute scripts if script blocking is disabled.

**Appearance > System / Light / Dark** controls the native GUI and remembers your
choice across restarts. System is the default and reacts to desktop appearance
changes through the freedesktop Settings portal, falling back to Qt's platform
palette when the portal is unavailable. The Appearance menu is also available
from the tray. This does not force-recolor websites or modify saved-page styling;
websites retain their own appearance.

The tray menu provides **Show browser**, **Hide browser**, **Save page**,
**Open last saved page**, **Output folder**, and **Quit**. Closing the window
hides it to the tray. If no tray host is detected, the hide action is omitted
and closing quits. Starting another instance brings the existing window forward.
GNOME usually needs an AppIndicator extension to display tray icons.

The browser has no Node.js integration. Native GUI actions are not exposed to
websites; the capture bridge lives in WebEngine's isolated application world and
is active only during saving. Website permission requests are denied. The
Chromium sandbox is not disabled by the application or packaging.

Pages may require signing in or scrolling before capture. DRM, streaming media,
and inaccessible resources cannot be made into complete offline archives.
Most extension settings and features, including annotation editing, profiles,
selection saving, cloud destinations, and a multi-tab UI, are not implemented
in this desktop version. This settings dialog is not extension feature parity.

Linux must permit Chromium's user-namespace sandbox. Do not run the application
as root or disable its sandbox. Without FUSE, launch with
`./SingleFile-Qt-1.0.3-x86_64.AppImage --appimage-extract-and-run`.

## Checks and redistribution

```sh
ctest --test-dir desktop/build --output-on-failure
node --test desktop/checks/graphics-loader.check.cjs
```

The native tests need a display (or `xvfb-run`). They exercise WebEngine, save a
local fixture with cross-origin imagery, stop the server, and check the archive's
text, styling, and image offline. Set `SINGLEFILE_TEST_OUTPUT` to a new directory
to retain the HTML and screenshot. Root-only CI environments may disable the
sandbox for these local-fixture checks; that is not a production launch setting.

To check an extracted AppImage's startup and single-instance activation with a
long portable home path, set `SINGLEFILE_TEST_BIN` to its `AppRun` before running
CTest. The test starts two instances using a temporary profile and stops them.

Qt and WebEngine copyright notices are retained under `share/licenses` in the
image. When redistributing, retain the notices and provide corresponding source
as required by the application's AGPL and Qt's applicable licenses. The dynamically
linked Qt libraries remain replaceable in the extracted bundle. Extension changes
must still be built and verified using the extension's separate workflow.

const { test } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs/promises");
const os = require("node:os");
const path = require("node:path");
const { spawnSync, execFileSync } = require("node:child_process");
const { useHostWaylandLibraries } = require("../graphics-libraries.cjs");

test("host graphics drivers resolve newer Wayland symbols after pruning", async () => {
	const directory = await fs.mkdtemp(path.join(os.tmpdir(), "singlefile-wayland-test-"));
	try {
		const bundle = path.join(directory, "bundle");
		const host = path.join(directory, "host");
		const plugins = path.join(bundle, "qt6/plugins");
		await fs.mkdir(plugins, { recursive: true });
		await fs.mkdir(host);
		const write = async (name, source) => {
			const filename = path.join(directory, name);
			await fs.writeFile(filename, source);
			return filename;
		};
		const oldWayland = await write("old.c", "void *wl_display_connect(const char *name) { (void)name; return 0; }\n");
		const newWayland = await write("new.c", "void *wl_display_connect(const char *name) { (void)name; return 0; }\nint wl_display_create_queue_with_name(void) { return 42; }\n");
		const mesa = await write("mesa.c", "extern void *wl_display_create_queue_with_name(void *, const char *);\nvoid *(*mesa_symbol)(void *, const char *) = wl_display_create_queue_with_name;\nint mesa_probe(void) { return mesa_symbol ? 42 : 0; }\n");
		const main = await write("main.c", [
			"#include <dlfcn.h>",
			"#include <stdio.h>",
			"extern void *wl_display_connect(const char *);",
			"int main(void) {",
			"  (void)wl_display_connect(\"singlefile-nonexistent-display\");",
			"  void *p = dlopen(\"libEGL_mesa_fixture.so\", RTLD_NOW);",
			"  if (!p) { fprintf(stderr, \"%s\\n\", dlerror()); return 2; }",
			"  int (*probe)(void) = (int (*)(void))dlsym(p, \"mesa_probe\");",
			"  return !probe || probe() != 42;",
			"}", ""
		].join("\n"));
		const compile = args => execFileSync("cc", args, { stdio: "pipe" });
		compile(["-shared", "-fPIC", "-Wl,-soname,libwayland-client.so.0", oldWayland, "-o", path.join(bundle, "libwayland-client.so.0")]);
		if (process.env.SINGLEFILE_TEST_WAYLAND_CLIENT) {
			await fs.copyFile(process.env.SINGLEFILE_TEST_WAYLAND_CLIENT, path.join(host, "libwayland-client.so.0"));
		} else {
			compile(["-shared", "-fPIC", "-Wl,-soname,libwayland-client.so.0", newWayland, "-o", path.join(host, "libwayland-client.so.0")]);
		}
		compile(["-shared", "-fPIC", mesa, "-L", host, "-l:libwayland-client.so.0", "-o", path.join(host, "libEGL_mesa_fixture.so")]);
		compile([main, "-L", bundle, "-l:libwayland-client.so.0", "-ldl", "-o", path.join(directory, "probe")]);
		await fs.writeFile(path.join(plugins, "libwayland-egl.so.1"), "nested fixture");
		await fs.symlink("libwayland-client.so.0", path.join(bundle, "libwayland-client.so"));
		await fs.writeFile(path.join(bundle, "libwayland-custom.so.1"), "keep");
		const run = () => spawnSync(path.join(directory, "probe"), [], {
			encoding: "utf8", env: { ...process.env, LD_LIBRARY_PATH: `${bundle}:${host}` }
		});
		const before = run();
		assert.equal(before.status, 2);
		assert.match(before.stderr, /undefined symbol: wl_display_create_queue_with_name/);
		const removed = await useHostWaylandLibraries(bundle);
		assert.equal(removed.length, 3);
		assert.equal(await fs.readFile(path.join(bundle, "libwayland-custom.so.1"), "utf8"), "keep");
		const after = run();
		assert.equal(after.status, 0, after.stderr);
		const appdir = process.env.SINGLEFILE_TEST_APPDIR;
		if (appdir) {
			const linkerName = process.arch === "x64" ? "ld-linux-x86-64.so.2" : "ld-linux-aarch64.so.1";
			const packaged = spawnSync(path.join(appdir, "shared/lib", linkerName), [
				"--library-path", `${path.join(appdir, "shared/lib")}:${host}`, path.join(directory, "probe")
			], { encoding: "utf8" });
			assert.equal(packaged.status, 0, packaged.stderr);
		}
	} finally {
		await fs.rm(directory, { recursive: true, force: true });
	}
});

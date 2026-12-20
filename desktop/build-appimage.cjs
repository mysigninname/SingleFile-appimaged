const fs = require("node:fs/promises");
const path = require("node:path");
const { createHash } = require("node:crypto");
const { execFileSync } = require("node:child_process");
const metadata = require("./package.json");
const { useHostWaylandLibraries } = require("./graphics-libraries.cjs");

const architectures = {
	x64: {
		name: "x86_64",
		runtime: "617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46",
		sharun: "f35d4f59f2e0b1a5ec12ef126d78197fd4fd14c6f99b4b16dee6a5ddad6baa93",
		appimagetool: "e8c1169c4af66c3184d7ee110713d4be04befe671fa358e2c1591ee840553b03"
	},
	arm64: {
		name: "aarch64",
		runtime: "9a72a744d221576c9347ec074243acc5c3c7568896b12714e0e82e9f0bf47900",
		sharun: "bf3b8cc04e3025ef9dcd2718ee4728ccc68c941dadeeac7fdf778fc2c99d8b31",
		appimagetool: "d6a061996de690434996c2a523eafedd0a23780aaf02d69ce364537e71607e94"
	}
};
const cache = path.join(__dirname, ".cache");
const dist = path.join(__dirname, "dist");

function run(command, args, options = {}) {
	execFileSync(command, args, { stdio: "inherit", ...options });
}

function qtPath(name) {
	return execFileSync("qtpaths6", ["--query", name], { encoding: "utf8" }).trim();
}

async function sharedLibraries(directory) {
	const libraries = [];
	for (const entry of await fs.readdir(directory, { withFileTypes: true })) {
		const filename = path.join(directory, entry.name);
		if (entry.isDirectory()) {
			libraries.push(...await sharedLibraries(filename));
		} else if (/\.so(?:\.\d+)*$/.test(entry.name)) {
			libraries.push(filename);
		}
	}
	return libraries;
}

async function tool(name, url, checksum) {
	const filename = path.join(cache, name);
	try {
		await fs.access(filename);
	} catch (error) {
		if (error.code !== "ENOENT") {
			throw error;
		}
		run("curl", ["--fail", "--location", "--retry", "3", "--output", `${filename}.download`, url]);
		await fs.rename(`${filename}.download`, filename);
	}
	const digest = createHash("sha256").update(await fs.readFile(filename)).digest("hex");
	if (digest !== checksum) {
		throw new Error(`${name} checksum mismatch. Remove ${filename} and verify the upstream release before updating its pinned checksum.`);
	}
	await fs.chmod(filename, 0o755);
	return filename;
}

async function build() {
	const arch = architectures[process.arch];
	if (process.platform !== "linux" || !arch) {
		throw new Error("Build on a native x86_64 or aarch64 Linux machine.");
	}
	run("cmake", ["-S", __dirname, "-B", path.join(__dirname, "build"), "-DCMAKE_BUILD_TYPE=Release"]);
	run("cmake", ["--build", path.join(__dirname, "build"), "--parallel", "2"]);
	await fs.mkdir(cache, { recursive: true });
	await fs.mkdir(dist, { recursive: true });
	const sharun = await tool(`sharun-${arch.name}-aio`, `https://github.com/VHSgunzo/sharun/releases/download/v0.8.1/sharun-${arch.name}-aio`, arch.sharun);
	const appimagetool = await tool(`appimagetool-${arch.name}.AppImage`, `https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-${arch.name}.AppImage`, arch.appimagetool);
	const appimageRuntime = await tool(`runtime-${arch.name}`, `https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-${arch.name}`, arch.runtime);
	const work = await fs.mkdtemp(path.join(cache, "build-"));
	try {
		const appdir = path.join(work, "SingleFile.AppDir");
		run(sharun, ["lib4bin", "--hard-links", "--with-hooks", "--dst-dir", appdir,
			path.join(__dirname, "build/singlefile"), path.join(qtPath("QT_INSTALL_LIBEXECS"), "QtWebEngineProcess")]);
		const plugins = path.join(appdir, "shared/lib/qt6/plugins");
		await fs.mkdir(plugins, { recursive: true });
		for (const directory of ["platforms", "platforminputcontexts", "platformthemes", "imageformats",
			"iconengines", "tls", "xcbglintegrations", "wayland-shell-integration",
			"wayland-graphics-integration-client", "wayland-decoration-client"]) {
			const source = path.join(qtPath("QT_INSTALL_PLUGINS"), directory);
			try {
				await fs.access(source);
			} catch (error) {
				if (error.code !== "ENOENT" || ["platforms", "tls"].includes(directory)) {
					throw error;
				}
				continue;
			}
			await fs.cp(source, path.join(plugins, directory), { recursive: true });
		}
		run(sharun, ["lib4bin", "--libs-only", "--with-hooks", "--dst-dir", appdir, ...await sharedLibraries(plugins)]);
		// Host Mesa is loaded dynamically and must use the host's matching Wayland ABI.
		const removed = await useHostWaylandLibraries(path.join(appdir, "shared/lib"));
		if (!removed.some(filename => path.basename(filename).startsWith("libwayland-client.so"))) {
			throw new Error("Expected a bundled Wayland client library to prune; check lib4bin output.");
		}
		await fs.mkdir(path.join(appdir, "share/qt6"), { recursive: true });
		await fs.cp(path.join(qtPath("QT_INSTALL_DATA"), "resources"), path.join(appdir, "share/qt6/resources"), { recursive: true });
		await fs.mkdir(path.join(appdir, "share/qt6/translations"), { recursive: true });
		await fs.cp(path.join(qtPath("QT_INSTALL_TRANSLATIONS"), "qtwebengine_locales"),
			path.join(appdir, "share/qt6/translations/qtwebengine_locales"), { recursive: true });
		await fs.writeFile(path.join(appdir, "bin/qt.conf"), [
			"[Paths]", "Prefix=..", "Plugins=shared/lib/qt6/plugins",
			"Data=share/qt6", "Translations=share/qt6/translations", "LibraryExecutables=bin", ""
		].join("\n"));
		await fs.link(path.join(appdir, "sharun"), path.join(appdir, "AppRun"));
		await fs.writeFile(path.join(appdir, ".app"), "singlefile\n");
		await fs.writeFile(path.join(appdir, "singlefile.desktop"), [
			"[Desktop Entry]", "Type=Application", "Name=SingleFile", "Comment=Browse and archive web pages",
			"Exec=singlefile", "Icon=singlefile", "Terminal=false", "Categories=Network;WebBrowser;", ""
		].join("\n"));
		await fs.copyFile(path.join(__dirname, "../src/ui/resources/icon_128.png"), path.join(appdir, "singlefile.png"));
		await fs.copyFile(path.join(appdir, "singlefile.png"), path.join(appdir, ".DirIcon"));
		await fs.mkdir(path.join(appdir, "share/fonts"), { recursive: true });
		await fs.cp("/usr/share/fonts/truetype/dejavu", path.join(appdir, "share/fonts/dejavu"), { recursive: true });
		await fs.mkdir(path.join(appdir, "etc/fonts"), { recursive: true });
		await fs.writeFile(path.join(appdir, "etc/fonts/fonts.conf"), "<?xml version=\"1.0\"?><!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\"><fontconfig><dir prefix=\"relative\">../../share/fonts</dir><cachedir prefix=\"xdg\">fontconfig</cachedir></fontconfig>\n");
		const licenses = path.join(appdir, "share/licenses");
		await fs.mkdir(licenses, { recursive: true });
		await fs.copyFile(path.join(__dirname, "../LICENSE"), path.join(licenses, "SingleFile-AGPL-3.0.txt"));
		for (const [name, library] of [["QtBase", "libQt6Core.so.6"], ["QtWebEngine", "libQt6WebEngineCore.so.6"],
			["QtWebChannel", "libQt6WebChannel.so.6"]]) {
			const resolved = await fs.realpath(path.join(qtPath("QT_INSTALL_LIBS"), library));
			const owner = execFileSync("dpkg-query", ["-S", resolved], { encoding: "utf8" }).split(": ")[0].split(":")[0];
			await fs.copyFile(`/usr/share/doc/${owner}/copyright`, path.join(licenses, `${name}-copyright`));
		}
		const output = path.join(dist, `SingleFile-Qt-${metadata.version}-${arch.name}.AppImage`);
		run(appimagetool, ["--appimage-extract-and-run", "--runtime-file", appimageRuntime, appdir, output], { env: { ...process.env, ARCH: arch.name } });
		console.log(`Built ${output}`);
	} finally {
		await fs.rm(work, { recursive: true, force: true });
	}
}

build().catch(error => {
	console.error(error.message);
	process.exitCode = 1;
});

const fs = require("node:fs/promises");
const path = require("node:path");

async function useHostWaylandLibraries(directory) {
	const removed = [];
	for (const entry of await fs.readdir(directory, { withFileTypes: true })) {
		const filename = path.join(directory, entry.name);
		if (entry.isDirectory()) {
			removed.push(...await useHostWaylandLibraries(filename));
		} else if (/^libwayland-(client|server|cursor|egl)\.so(?:\.\d+)*$/.test(entry.name)) {
			await fs.unlink(filename);
			removed.push(filename);
		}
	}
	return removed;
}

module.exports = { useHostWaylandLibraries };

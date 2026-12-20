(async () => {
	const token = CAPTURE_TOKEN;
	const channel = await new Promise(resolve => new QWebChannel(qt.webChannelTransport, resolve));
	const bridge = channel.objects.capture;
	const pending = new Map();
	let next = 0;
	const onResource = (id, status, headers, data, error) => {
		const request = pending.get(id);
		if (!request) {
			return;
		}
		pending.delete(id);
		if (error) {
			request.reject(new Error(error));
		} else {
			const bytes = Uint8Array.from(atob(data), character => character.charCodeAt(0));
			request.resolve({
				status,
				headers: new Headers(headers),
				arrayBuffer: async () => bytes.buffer
			});
		}
	};
	bridge.resourceReady.connect(onResource);
	try {
		const page = await singlefile.getPageData({
			removeHiddenElements: true,
			removeUnusedStyles: true,
			removeUnusedFonts: true,
			removeAlternativeImages: true,
			removeAlternativeFonts: true,
			removeAlternativeMedias: true,
			blockScripts: true,
			blockAudios: true,
			blockVideos: true,
			compressHTML: true,
			loadDeferredContent: true,
			loadDeferredContentMaxIdleTime: 1500,
			filenameTemplate: "{page-title}.html"
		}, {
			fetch: url => new Promise((resolve, reject) => {
				const id = next++;
				pending.set(id, { resolve, reject });
				bridge.fetch(token, id, String(url));
			})
		});
		bridge.complete(token, page.content, "");
	} catch (error) {
		bridge.complete(token, "", String(error.message || error));
	} finally {
		bridge.resourceReady.disconnect(onResource);
	}
})();

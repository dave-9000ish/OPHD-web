#pragma once

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

inline void syncWebPersistence()
{
#ifdef __EMSCRIPTEN__
	EM_ASM({
		if (typeof FS !== 'undefined' && FS.syncfs) {
			FS.syncfs(false, function(err) {
				if (err) { console.warn('IDBFS sync failed:', err); }
			});
		}
	});
#endif
}

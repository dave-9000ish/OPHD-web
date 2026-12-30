## Summary

- What changed and why?

## Testing

- Commands run / in-game or browser checks performed:

## Checklist

- [ ] `WARN_EXTRA="-Werror" make -j$(nproc) --keep-going check` passes with zero warnings
- [ ] `data/` and `nas2d-core/` submodules are untouched
- [ ] C++ files are pure ASCII, no hardcoded local paths, and no compiled `ophd.{js,wasm,data}` or `.xml` saves committed
- [ ] If `web/`, `#ifdef __EMSCRIPTEN__`, or assets changed: `python3 tools/build_web.py` succeeded with `ophd.data` < 24 MiB

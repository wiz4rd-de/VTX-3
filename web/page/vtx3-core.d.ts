// Types of the emscripten module that web/build.sh generates as ui/public/vtx3-core.js (web/worklet.cpp).
// Only the factory is typed here; web/page/vtx3-web-engine.js describes the instance it uses.
declare function createVtx3Core(moduleArg?: Record<string, unknown>): Promise<unknown>;
export default createVtx3Core;

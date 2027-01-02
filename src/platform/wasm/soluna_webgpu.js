// Sokol resets unused slots with a null handle. Older WebGPU implementations
// reject those resets and the five-argument overload with shared WASM memory.
// Use the sequence overload with just the requested range of offsets.
const solunaSetBindGroup = (passPtr, index, groupPtr, count, offsetsPtr) => {
#if ASSERTIONS
  assert(index >= 0);
#endif
  const group = WebGPU.getJsObject(groupPtr);
  if (!group) return;
  const pass = WebGPU.getJsObject(passPtr);
  if (!count) return pass.setBindGroup(index, group);
  const start = {{{ getHeapOffset('offsetsPtr', 'u32') }}};
  pass.setBindGroup(index, group, HEAPU32.subarray(start, start + count));
};

// Keep Dawn's dependencies and signatures. Fail at link time on an incompatible port.
for (const encoder of ['ComputePass', 'RenderPass', 'RenderBundle']) {
  const name = 'wgpu' + encoder + 'EncoderSetBindGroup';
  if (typeof LibraryManager.library[name] !== 'function') {
    throw new Error('Missing emdawnwebgpu binding: ' + name);
  }
  addToLibrary({[name]: solunaSetBindGroup});
}

// Exercise the linked JS bindings in Node without a GPU or window.
#include <assert.h>
#include <stdint.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#include <webgpu/webgpu.h>

static bool
frame(double time, void *data) {
	int *calls = data;
	assert(time == 42);
	return ++*calls < 2;
}

int
main(void) {
	EM_ASM({
		globalThis.devicePixelRatio = 2;
		globalThis.requestAnimationFrame = tick => tick(42);
	});
	assert(emscripten_get_device_pixel_ratio() == 2);
	int calls = 0;
	emscripten_request_animation_frame_loop(frame, &calls);
	assert(calls == 2);
	EM_ASM({
		Module.solunaGetPixelRatio = () => 1.25;
		Module.solunaRequestFrame = tick => tick(42);
		globalThis.requestAnimationFrame = () => { throw Error("unexpected browser frame"); };
	});
	assert(emscripten_get_device_pixel_ratio() == 1.25);
	calls = 0;
	emscripten_request_animation_frame_loop(frame, &calls);
	assert(calls == 2);
	EM_ASM({
		Module.solunaGetPixelRatio = () => 0;
		const pass = { setBindGroup(index, group, offsets) {
			if (index !== 3 || group !== 2) throw Error("invalid bind group");
			if (arguments.length === 2) { Module.empty++; return; }
			if (arguments.length !== 3 || offsets.length !== 2 ||
				offsets[0] !== 16 || offsets[1] !== 32) throw Error("wrong offsets");
			Module.bound++;
		} };
		Module.empty = Module.bound = 0;
		WebGPU.getJsObject = ptr => ptr === 1 ? pass : ptr;
	});
	assert(emscripten_get_device_pixel_ratio() == 2);
	const uint32_t offsets[] = { 0, 16, 32, 48 };
	wgpuRenderPassEncoderSetBindGroup((WGPURenderPassEncoder)1, 3, NULL, 0, NULL);
	wgpuRenderPassEncoderSetBindGroup((WGPURenderPassEncoder)1, 3, (WGPUBindGroup)2, 0, NULL);
	wgpuRenderPassEncoderSetBindGroup((WGPURenderPassEncoder)1, 3, (WGPUBindGroup)2, 2, offsets + 1);
	wgpuComputePassEncoderSetBindGroup((WGPUComputePassEncoder)1, 3, (WGPUBindGroup)2, 2, offsets + 1);
	wgpuRenderBundleEncoderSetBindGroup((WGPURenderBundleEncoder)1, 3, (WGPUBindGroup)2, 2, offsets + 1);
	assert(EM_ASM_INT({ return Module.empty; }) == 1);
	assert(EM_ASM_INT({ return Module.bound; }) == 3);
	return 0;
}

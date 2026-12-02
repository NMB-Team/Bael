package bael.vulkan;

import bael.vulkan.command.Commands.VkCommandBuffer;
import bael.vulkan.command.Commands.VkCommandBufferAllocateInfo;
import bael.vulkan.command.Commands.VkCommandPool;
import bael.vulkan.command.Commands.VkCommandPoolCreateInfo;
import bael.vulkan.command.Commands.VkFence;
import bael.vulkan.command.Commands.VkFenceCreateInfo;
import bael.vulkan.command.Commands.VkSemaphore;
import bael.vulkan.command.Commands.VkSemaphoreCreateInfo;
import bael.vulkan.command.Commands.VkSubmitInfo;
import bael.vulkan.Types.ArrayStruct;
import bael.vulkan.descriptor.Descriptors.VkCopyDescriptorSet;
import bael.vulkan.descriptor.Descriptors.VkDescriptorPool;
import bael.vulkan.descriptor.Descriptors.VkDescriptorPoolCreateInfo;
import bael.vulkan.descriptor.Descriptors.VkDescriptorSet;
import bael.vulkan.descriptor.Descriptors.VkDescriptorSetAllocateInfo;
import bael.vulkan.descriptor.Descriptors.VkDescriptorSetLayout;
import bael.vulkan.descriptor.Descriptors.VkDescriptorSetLayoutCreateInfo;
import bael.vulkan.descriptor.Descriptors.VkDescriptorType;
import bael.vulkan.descriptor.Descriptors.VkWriteDescriptorSet;
import bael.vulkan.memory.Memory.VkBuffer;
import bael.vulkan.memory.Memory.VkBufferCreateInfo;
import bael.vulkan.memory.Memory.VkDeviceMemory;
import bael.vulkan.memory.Memory.VkImage;
import bael.vulkan.memory.Memory.VkImageCreateInfo;
import bael.vulkan.memory.Memory.VkImageLayout;
import bael.vulkan.memory.Memory.VkImageView;
import bael.vulkan.memory.Memory.VkImageViewCreateInfo;
import bael.vulkan.memory.Memory.VkMemoryAllocateInfo;
import bael.vulkan.memory.Memory.VkMemoryPropertyFlag;
import bael.vulkan.memory.Memory.VkMemoryRequirements;
import bael.vulkan.memory.Memory.VkMemoryRequirementsInfo;
import bael.vulkan.memory.Memory.VkMemoryHeapBudgetInfo;
import bael.vulkan.format.Formats.VkFormat;
import bael.vulkan.format.Formats.VkFormatProperties;
import bael.vulkan.pipeline.Pipeline.VkGraphicsPipeline;
import bael.vulkan.pipeline.Pipeline.VkGraphicsPipelineCreateInfo;
import bael.vulkan.pipeline.Pipeline.VkComputePipeline;
import bael.vulkan.pipeline.Pipeline.VkComputePipelineCreateInfo;
import bael.vulkan.device.DeviceLimits.VkPhysicalDeviceLimits;
import bael.vulkan.pipeline.Pipeline.VkPipelineLayout;
import bael.vulkan.pipeline.Pipeline.VkPipelineLayoutCreateInfo;
import bael.vulkan.query.Queries.VkQueryPool;
import bael.vulkan.query.Queries.VkQueryPoolCreateInfo;
import bael.vulkan.query.Queries.VkQueryResultFlag;
import bael.vulkan.shader.ShaderModule.VkShaderModule;
import bael.vulkan.render.RenderPass.VkFramebuffer;
import bael.vulkan.render.RenderPass.VkFramebufferCreateInfo;
import bael.vulkan.render.RenderPass.VkRenderPass;
import bael.vulkan.render.RenderPass.VkRenderPassCreateInfo;
import bael.vulkan.sampler.Samplers.VkSampler;
import bael.vulkan.sampler.Samplers.VkSamplerCreateInfo;
import bael.PresentMode;
import bael.postprocess.PostProcessDevice;

enum abstract VkWsiStatus(Int) from Int to Int {
	final Error = -1;
	final Success = 0;
	final Suboptimal = 1;
	final OutOfDate = 2;
	final SurfaceLost = 3;
	final DeviceLost = 4;
	final Deferred = 5;
}

@:keep @:struct class VkSwapchainInfo {
	public var width:Int;
	public var height:Int;
	public var presentMode:PresentMode;
	public var format:VkFormat;
	public var actualWidth:Int;
	public var actualHeight:Int;
	public var transferSource:Int;
	public var actualPresentMode:Int;
	public var scaling:Int;

	public function new(width:Int, height:Int, presentMode:PresentMode) {
		this.width = width;
		this.height = height;
		this.presentMode = presentMode;
	}
}

@:hlNative("bael", "vulkan_vk_")
abstract Context(hl.Abstract<"vk_context">) {
	public function destroyContext():Bool {
		return false;
	}

	public function getContextReport():hl.Bytes {
		return null;
	}

	public function getCapabilityFlags():Int {
		return 0;
	}

	public function getMaxUpdateAfterBindDescriptors():Int
		return 0;

	public function getMaxPerStageUpdateAfterBindResources():Int
		return 0;

	public function getMaxPerStageUpdateAfterBindSamplers():Int
		return 0;

	public function getMaxPerStageUpdateAfterBindSampledImages():Int
		return 0;

	public function getMaxPerStageUpdateAfterBindStorageBuffers():Int
		return 0;

	public function getMaxUpdateAfterBindSamplers():Int
		return 0;

	public function getMaxUpdateAfterBindSampledImages():Int
		return 0;

	public function getMaxUpdateAfterBindStorageBuffers():Int
		return 0;

	public function getDeviceApiVersion():Int {
		return 0;
	}

	public function getVendorId():Int {
		return 0;
	}

	public function getDeviceId():Int {
		return 0;
	}

	public function getDriverVersion():Int {
		return 0;
	}

	public function getPostProcessDevice():PostProcessDevice {
		final device = new PostProcessDevice(Vulkan, null);
		fillPostProcessDevice(device);
		return device;
	}

	function fillPostProcessDevice(device:PostProcessDevice):Void {}

	public function getGraphicsQueueFamily():Int {
		return 0;
	}

	public function getPresentQueueFamily():Int {
		return 0;
	}

	public function getComputeQueueFamily():Int {
		return 0;
	}

	public function getTransferQueueFamily():Int {
		return 0;
	}

	public function getGraphicsTimestampValidBits():Int {
		return 0;
	}

	public function getTimestampPeriod():Float {
		return 0;
	}

	public function getLimits():VkPhysicalDeviceLimits {
		return null;
	}

	public function getMemoryTypeCount():Int {
		return 0;
	}

	public function getMemoryTypeProperties(index:Int):Int {
		return 0;
	}

	public function getMemoryTypeHeapIndex(index:Int):Int {
		return 0;
	}

	public function getMemoryHeapCount():Int {
		return 0;
	}

	public function getMemoryHeapSize(index:Int):hl.I64 {
		return 0;
	}

	public function getMemoryHeapFlags(index:Int):Int {
		return 0;
	}

	public function hasMemoryBudget():Bool {
		return false;
	}

	public function getMemoryHeapBudget(index:Int, info:VkMemoryHeapBudgetInfo):Bool {
		return false;
	}

	public function setBufferName(buffer:VkBuffer, name:hl.Bytes):Bool {
		return false;
	}

	public function setImageName(image:VkImage, name:hl.Bytes):Bool {
		return false;
	}

	public function setImageViewName(view:VkImageView, name:hl.Bytes):Bool {
		return false;
	}

	public function setMemoryName(memory:VkDeviceMemory, name:hl.Bytes):Bool {
		return false;
	}

	public function getDeviceName() {
		return @:privateAccess String.fromUTF8(get_device_name());
	}

	public function getPdeviceFormatProps(format:VkFormat, props:VkFormatProperties) {}

	function get_device_name():hl.Bytes {
		return null;
	}

	public function initSwapchain(info:VkSwapchainInfo, outImages:hl.NativeArray<VkImage>):VkWsiStatus {
		return 0;
	}

	public function createCommandPool(inf:VkCommandPoolCreateInfo):VkCommandPool {
		return null;
	}

	public function createQueryPool(inf:VkQueryPoolCreateInfo):VkQueryPool {
		return null;
	}

	public function getQueryPoolResults(pool:VkQueryPool, firstQuery:Int, queryCount:Int, dataSize:Int, data:hl.Bytes, stride:hl.I64, flags:haxe.EnumFlags<VkQueryResultFlag>):Int {
		return 0;
	}

	public function allocateCommandBuffers(inf:VkCommandBufferAllocateInfo, buffers:hl.NativeArray<VkCommandBuffer>):Int {
		return 0;
	}

	public function acquireNextImage(sem:VkSemaphore, outImage:hl.Ref<Int>):VkWsiStatus {
		return 0;
	}

	public function createSampler(inf:VkSamplerCreateInfo):VkSampler {
		return null;
	}

	public function createSemaphore(inf:VkSemaphoreCreateInfo):VkSemaphore {
		return null;
	}

	public function waitForFence(fence:VkFence, timeout:Float):Int {
		return 0;
	}

	public function resetFence(fence:VkFence):Int {
		return 0;
	}

	public function getFenceStatus(fence:VkFence):Int {
		return 0;
	}

	public function createFence(inf:VkFenceCreateInfo):VkFence {
		return null;
	}

	public function createShaderModule(source:hl.Bytes, len:Int):VkShaderModule {
		return null;
	}

	public function setShaderModuleName(module:VkShaderModule, name:hl.Bytes):Bool {
		return false;
	}

	public function createGraphicsPipeline(inf:VkGraphicsPipelineCreateInfo):VkGraphicsPipeline {
		return null;
	}

	public function createComputePipeline(inf:VkComputePipelineCreateInfo):VkComputePipeline {
		return null;
	}

	public function createPipelineLayout(inf:VkPipelineLayoutCreateInfo):VkPipelineLayout {
		return null;
	}

	public function createRenderPass(inf:VkRenderPassCreateInfo):VkRenderPass {
		return null;
	}

	public function createDescriptorSetLayout(inf:VkDescriptorSetLayoutCreateInfo):VkDescriptorSetLayout {
		return null;
	}

	public function createDescriptorPool(inf:VkDescriptorPoolCreateInfo):VkDescriptorPool {
		return null;
	}

	public function allocateDescriptorSets(inf:VkDescriptorSetAllocateInfo, sets:hl.NativeArray<VkDescriptorSet>):Int {
		return 0;
	}

	public function resetDescriptorPool(pool:VkDescriptorPool):Int {
		return 0;
	}

	public function updateDescriptorBatch(count:Int, writes:hl.NativeArray<VkWriteDescriptorSet>) {}

	public function updateDescriptorSets(writeCount:Int, write:ArrayStruct<VkWriteDescriptorSet>, copyCount:Int, copy:ArrayStruct<VkCopyDescriptorSet>) {}

	public function updateDescriptorImageSampler(set:VkDescriptorSet, binding:Int, arrayElement:Int, view:VkImageView, sampler:VkSampler, layout:VkImageLayout) {}

	public function updateDescriptorSampledImage(set:VkDescriptorSet, binding:Int, arrayElement:Int, view:VkImageView, layout:VkImageLayout) {}

	public function updateDescriptorSampler(set:VkDescriptorSet, binding:Int, arrayElement:Int, sampler:VkSampler) {}

	public function updateDescriptorSampledImageRange(set:VkDescriptorSet, binding:Int, firstElement:Int, views:hl.NativeArray<VkImageView>, layout:VkImageLayout) {}

	public function updateDescriptorSamplerRange(set:VkDescriptorSet, binding:Int, firstElement:Int, samplers:hl.NativeArray<VkSampler>) {}

	public function updateDescriptorStorageImage(set:VkDescriptorSet, binding:Int, arrayElement:Int, view:VkImageView, layout:VkImageLayout) {}

	public function updateDescriptorBuffer(set:VkDescriptorSet, binding:Int, descriptorType:VkDescriptorType, buffer:VkBuffer, offset:hl.I64, range:hl.I64) {}

	public function updateDescriptorBufferElement(set:VkDescriptorSet, binding:Int, arrayElement:Int, descriptorType:VkDescriptorType, buffer:VkBuffer, offset:hl.I64, range:hl.I64) {}

	public function updateDescriptorBufferRange(set:VkDescriptorSet, binding:Int, firstElement:Int, descriptorType:VkDescriptorType, buffers:hl.NativeArray<VkBuffer>, ranges:hl.NativeArray<hl.I64>) {}

	public function createFramebuffer(inf:VkFramebufferCreateInfo):VkFramebuffer {
		return null;
	}

	public function createImageView(inf:VkImageViewCreateInfo):VkImageView {
		return null;
	}

	public function createBuffer(inf:VkBufferCreateInfo):VkBuffer {
		return null;
	}

	public function createBuffer64(size:hl.I64, usage:haxe.EnumFlags<bael.vulkan.memory.Memory.VkBufferUsageFlag>):VkBuffer {
		return null;
	}

	public function getBufferMemoryRequirements(b:VkBuffer, inf:VkMemoryRequirements) {}

	public function getBufferMemoryRequirements2(b:VkBuffer, inf:VkMemoryRequirementsInfo) {}

	public function allocateMemory(inf:VkMemoryAllocateInfo):VkDeviceMemory {
		return null;
	}

	public function allocateMemory64(size:hl.I64, memoryTypeIndex:Int, dedicatedBuffer:VkBuffer, dedicatedImage:VkImage):VkDeviceMemory {
		return null;
	}

	public function bindBufferMemory(b:VkBuffer, mem:VkDeviceMemory, memOffset:Int) {
		return false;
	}

	public function bindBufferMemory64(b:VkBuffer, mem:VkDeviceMemory, memOffset:hl.I64) {
		return false;
	}

	public function createImage(inf:VkImageCreateInfo):VkImage {
		return null;
	}

	public function getImageMemoryRequirements(b:VkImage, inf:VkMemoryRequirements) {}

	public function getImageMemoryRequirements2(b:VkImage, inf:VkMemoryRequirementsInfo) {}

	public function bindImageMemory(b:VkImage, mem:VkDeviceMemory, memOffset:Int) {
		return false;
	}

	public function bindImageMemory64(b:VkImage, mem:VkDeviceMemory, memOffset:hl.I64) {
		return false;
	}

	public function findMemoryType(allowed:Int, required:haxe.EnumFlags<VkMemoryPropertyFlag>):Int {
		return 0;
	}

	public function mapMemory(mem:VkDeviceMemory, offset:Int, size:Int, flags:Int):hl.Bytes {
		return null;
	}

	public function mapMemory64(mem:VkDeviceMemory, offset:hl.I64, size:hl.I64, flags:Int):hl.Bytes {
		return null;
	}

	public function flushMappedMemory(mem:VkDeviceMemory, offset:hl.I64, size:hl.I64):Int {
		return 0;
	}

	public function invalidateMappedMemory(mem:VkDeviceMemory, offset:hl.I64, size:hl.I64):Int {
		return 0;
	}

	public function unmapMemory(mem:VkDeviceMemory) {}

	public function queueSubmit(submit:VkSubmitInfo, fence:VkFence):Int {
		return 0;
	}

	public function submitCommand(command:VkCommandBuffer, fence:VkFence):Int {
		return 0;
	}

	public function queueWaitIdle():Int {
		return 0;
	}

	public function waitPresentation():Int {
		return 0;
	}

	public function collectSwapchains() {}

	public function abortSwapchainInitialization() {}

	public function waitIdle():Int {
		return 0;
	}

	public function present(sem:VkSemaphore, currentImage:Int):VkWsiStatus {
		return 0;
	}

	public function submitFrame(command:VkCommandBuffer, acquired:VkSemaphore, finished:VkSemaphore, fence:VkFence):Int {
		return 0;
	}

	public function destroyImage(img:VkImage) {}

	public function destroyImageView(view:VkImageView) {}

	public function destroyFramebuffer(buf:VkFramebuffer) {}

	public function destroyRenderPass(pass:VkRenderPass) {}

	public function freeCommandBuffers(pool:VkCommandPool, arr:hl.NativeArray<VkCommandBuffer>) {}

	public function destroyCommandPool(pool:VkCommandPool) {}

	public function destroyQueryPool(pool:VkQueryPool) {}

	public function destroyBuffer(buf:VkBuffer) {}

	public function destroyFence(fence:VkFence) {}

	public function destroySemaphore(sem:VkSemaphore) {}

	public function freeMemory(mem:VkDeviceMemory) {}

	public function destroyDescriptorPool(pool:VkDescriptorPool) {}

	public function destroySampler(sampler:VkSampler) {}

	public function destroyShaderModule(module:VkShaderModule) {}

	public function destroyPipelineLayout(layout:VkPipelineLayout) {}

	public function destroyGraphicsPipeline(pipeline:VkGraphicsPipeline) {}

	public function destroyComputePipeline(pipeline:VkComputePipeline) {}

	public function destroyDescriptorSetLayout(layout:VkDescriptorSetLayout) {}
}

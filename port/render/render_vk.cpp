/* PsyCross's renderer (GR_*) on Vulkan 1.0, for the Xbox 360 (vulkan4xenon) and
 * for a PC without a window (a software Vulkan, HOST_VK), so that the console's
 * renderer and shaders can be looked at before a run on the console.
 *
 * It draws what PsyX_render.cpp draws with OpenGL: PGXP vertices, a depth buffer
 * for opaque primitives, PSX textures decoded in the shader. The set-up, the
 * frame slots and the packed VRAM image come from ctr360 (GPL-3.0),
 * platform/xsdk/native_xsdk_video.c.
 *
 * - vram[] is the CPU's copy, little-endian on every host. What the CPU writes
 *   goes to the GPU's image in rectangles, at GR_UpdateVRAM.
 * - What the GPU writes to VRAM (each finished picture at the display's place,
 *   and drawing with dfe = 0) stays in the GPU's image. Only GR_CopyVRAM from
 *   the picture brings pixels back, two frames later and without waiting: the
 *   game does it for the sun's glare alone.
 * - Two frame slots, each with its command buffer, vertices and upload rows. The
 *   CPU records one while the GPU draws the other; when a slot's room runs out,
 *   it is submitted and the next one goes on. */
#include "PsyX/PsyX_render.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_globals.h"
#include "../gpu/PsyX_GPU.h"
#include "render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vulkan/vulkan.h>
extern "C" {
#include "psx_shaders.h"
}
#ifndef HOST_VK
#include <xsdk/kernel.h>
#include <xsdk/log.h>
#endif

enum
{
	RENDER_W = 1280, RENDER_H = 720,
	OFF_W = 512, OFF_H = 512,		/* drawing with dfe = 0 */
	BACK_SIZE = 64,					/* largest rectangle read back */
	VERTEX_BYTES = 6 * 1024 * 1024,	/* a slot's; one upload takes 2.9 MB at most */
	UPLOAD_BYTES = 5 * 1024 * 1024,	/* a slot's; the whole VRAM takes 2 MB */
	MAX_DIRTY = 24,
	FIRST_TEXTURE = 16, MAX_TEXTURES = 4,	/* the game's own: two fonts, digits */
	PAGES_TEXTURE = 8,				/* Render_SetPages's */
	SLOTS = 2
};

/* PsyCross state the game and PsyX_GPU.cpp share. */
TextureID g_whiteTexture = 2, g_vramTexture = 1;
int g_windowWidth = RENDER_W, g_windowHeight = RENDER_H;	/* gives the picture's shape, not its size */
int g_dbg_wireframeMode, g_dbg_texturelessMode;
int g_cfg_pgxpTextureCorrection = 1, g_cfg_pgxpZBuffer = 1, g_cfg_bilinearFiltering = 1;
int g_cfg_antialiasing = 2;	/* config.ini's: 0 none, 1 ctr360's edge smoothing, 2 four samples a pixel */
unsigned short vram[VRAM_WIDTH * VRAM_HEIGHT];

#define PSX_SCREEN_ASPECT (240.0f / 320.0f)

enum { PASS_MAIN, PASS_COLOR, PASS_SWAP, PASS_KINDS };	/* what a pipeline draws into */
enum { MAIN_LOAD, MAIN_CLEAR_DEPTH, MAIN_CLEAR, COLOR_LOAD, COLOR_CLEAR, SWAP_PASS, PASSES };
enum { SHADER_FLAT = 6, SHADER_COPY = 7, SHADER_PACK = 8, SHADER_SMOOTH = 9,
	SHADER_COVER = 10 /* and the texture's format */, SHADER_TEXTURE = 13, FRAGMENT_SHADERS = 14 };

struct Buffer { VkBuffer buffer; VkDeviceMemory memory; unsigned char* map; };
struct Target
{
	VkImage image; VkImageView view; VkFramebuffer framebuffer; VkImageLayout layout;
	VkDescriptorSet set; unsigned w, h; int kind;
};
struct Slot
{
	VkCommandBuffer cmd; VkFence fence; bool pending;
	VkQueryPool clock; bool timed;	/* the GPU's clock at the start and the end of cmd */
	int backState;					/* a readback copied into backBuffer by this slot */
	short backX, backY, backW, backH;
};
struct Rect { int x0, y0, x1, y1; };
struct Push { float a[4], b[4]; };

static struct
{
	VkInstance instance; VkPhysicalDevice physical; VkDevice device; VkQueue queue;
	VkCommandPool pool; VkRenderPass passes[PASSES];
	VkDescriptorSetLayout setLayout; VkPipelineLayout pipelineLayout; VkDescriptorPool descriptors;
	VkSampler sampler, vramSampler, smoothSampler;
	VkShaderModule vertexShaders[2], fragmentShaders[FRAGMENT_SHADERS];
	VkPipeline pipelines[PASS_KINDS][FRAGMENT_SHADERS][5][2][2];
	Target main, off, vram, back, movie, swap[3];
	bool pagesDrawn;				/* in this frame */
	Target pages;					/* 2 bytes a PSX pixel, as in vram's red and green */
	Target textures[MAX_TEXTURES]; unsigned textureCount; float textureW, textureH;
	VkImageView depthView;
	VkSampleCountFlagBits samples;	/* main's; when more than one, drawn in samplesView, averaged into main */
	VkImageView samplesView; VkDescriptorSet smoothMain;
	float clockPeriod;				/* ns a tick; 0 without a clock */
	Buffer vertices, uploads, backBuffer, shot;
	Slot slots[SLOTS]; unsigned slot;
	unsigned vertexCursor, vertexBase, vertexCount, uploadCursor;

	bool recording; Target* pass;	/* the pass being recorded */
	VkPipeline boundPipeline; VkDescriptorSet boundSet; Push push; bool pushValid; VkRect2D boundScissor; bool scissorValid;
	unsigned boundVertices;

	bool clearDepth, clearColor; float clearRGB[3];	/* what main's next pass starts with */
	bool offscreen; RECT16 offRect;
	bool scissorOn; VkRect2D scissor;
	BlendMode blend; int drawPrim; TextureID texture; TexFormat format;
	Push onScreen, offScreen;

	Rect dirty[MAX_DIRTY]; int dirtyCount;
	bool frameValid; RECT16 frameRect;	/* the last picture's place in VRAM */
	int backWanted; short backX, backY, backW, backH;	/* read back in the image `back`, not copied yet */

#ifndef HOST_VK
	VkSurfaceKHR surface; VkSwapchainKHR swapchain; VkFence acquireFence;
#endif
	unsigned swapCount;
} v;

static struct { unsigned frames, draws, triangles, passes, uploads, uploadKB, submits, waitUS, acquireUS, longestUS, submitUS, gpuLongestUS, pages; double gpuUS; } s_stats;

static struct { bool on; int logged, idle, done; Buffer buffer; } s_check;	/* see check() */

static unsigned microseconds()
{
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (unsigned)(now.tv_sec * 1000000ull + now.tv_nsec / 1000);
}

static void vk_check(VkResult result, const char* call)
{
	if (result == VK_SUCCESS) return;
	PsyX_Log_Error("[render] %s failed: %d\n", call, (int)result);
	exit(1);
}
#define VK(call) vk_check((call), #call)

/* ------------------------------------------------------------------ set-up */

static unsigned memory_type(unsigned bits, VkMemoryPropertyFlags wanted)
{
	VkPhysicalDeviceMemoryProperties memory;
	vkGetPhysicalDeviceMemoryProperties(v.physical, &memory);
	for (unsigned i = 0; i < memory.memoryTypeCount; i++)
		if ((bits >> i & 1) && (memory.memoryTypes[i].propertyFlags & wanted) == wanted) return i;
	PsyX_Log_Error("[render] no memory type for %x\n", (unsigned)wanted);
	exit(1);
}

/* cached: for the CPU to read; else GPU memory, write only. */
static void create_buffer(Buffer* b, unsigned bytes, VkBufferUsageFlags usage, bool cached)
{
	VkBufferCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; info.size = bytes; info.usage = usage;
	VK(vkCreateBuffer(v.device, &info, 0, &b->buffer));
	VkMemoryRequirements need;
	vkGetBufferMemoryRequirements(v.device, b->buffer, &need);
	VkMemoryAllocateInfo allocate = {};
	allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; allocate.allocationSize = need.size;
	allocate.memoryTypeIndex = memory_type(need.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
		VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | (cached ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0));
	VK(vkAllocateMemory(v.device, &allocate, 0, &b->memory));
	VK(vkBindBufferMemory(v.device, b->buffer, b->memory, 0));
	VK(vkMapMemory(v.device, b->memory, 0, VK_WHOLE_SIZE, 0, (void**)&b->map));
}

static VkImageView create_view(VkImage image, VkFormat format, VkImageAspectFlags aspect, VkComponentMapping channels = VkComponentMapping())
{
	VkImageViewCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO; info.image = image;
	info.viewType = VK_IMAGE_VIEW_TYPE_2D; info.format = format; info.components = channels;
	info.subresourceRange.aspectMask = aspect;
	info.subresourceRange.levelCount = info.subresourceRange.layerCount = 1;
	VkImageView view;
	VK(vkCreateImageView(v.device, &info, 0, &view));
	return view;
}

static VkImage create_image(unsigned w, unsigned h, VkFormat format, VkImageUsageFlags usage, VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT)
{
	VkImageCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO; info.imageType = VK_IMAGE_TYPE_2D; info.format = format;
	info.extent.width = w; info.extent.height = h; info.extent.depth = 1;
	info.mipLevels = info.arrayLayers = 1; info.samples = samples;
	info.tiling = VK_IMAGE_TILING_OPTIMAL; info.usage = usage;
	VkImage image;
	VK(vkCreateImage(v.device, &info, 0, &image));
	VkMemoryRequirements need;
	vkGetImageMemoryRequirements(v.device, image, &need);
	VkMemoryAllocateInfo allocate = {};
	allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; allocate.allocationSize = need.size;
	allocate.memoryTypeIndex = memory_type(need.memoryTypeBits, 0);
	VkDeviceMemory memory;
	VK(vkAllocateMemory(v.device, &allocate, 0, &memory));
	VK(vkBindImageMemory(v.device, image, memory, 0));
	return image;
}

static void create_framebuffer(Target* t, VkRenderPass pass, VkImageView depth)
{
	const bool averaged = depth && v.samples != VK_SAMPLE_COUNT_1_BIT;
	VkImageView views[3] = { averaged ? v.samplesView : t->view, depth, t->view };
	VkFramebufferCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO; info.renderPass = pass;
	info.attachmentCount = averaged ? 3 : depth ? 2 : 1; info.pAttachments = views;
	info.width = t->w; info.height = t->h; info.layers = 1;
	VK(vkCreateFramebuffer(v.device, &info, 0, &t->framebuffer));
}

static VkDescriptorSet create_set(const Target* t, VkSampler sampler)
{
	VkDescriptorSetAllocateInfo allocate = {};
	allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO; allocate.descriptorPool = v.descriptors;
	allocate.descriptorSetCount = 1; allocate.pSetLayouts = &v.setLayout;
	VkDescriptorSet set;
	VK(vkAllocateDescriptorSets(v.device, &allocate, &set));
	VkDescriptorImageInfo image = { sampler, t->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
	VkWriteDescriptorSet write = {};
	write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; write.dstSet = set; write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; write.pImageInfo = &image;
	vkUpdateDescriptorSets(v.device, 1, &write, 0, 0);
	return set;
}

static void create_target(Target* t, unsigned w, unsigned h, int kind, VkSampler sampler)
{
	t->w = w; t->h = h; t->kind = kind; t->layout = VK_IMAGE_LAYOUT_UNDEFINED;
	t->image = create_image(w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
		VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
	t->view = create_view(t->image, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_ASPECT_COLOR_BIT);
	if (kind == PASS_MAIN)
	{
		VkImage depth = create_image(w, h, VK_FORMAT_D24_UNORM_S8_UINT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, v.samples);
		if (v.samples != VK_SAMPLE_COUNT_1_BIT)
			v.samplesView = create_view(create_image(w, h, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, v.samples),
				VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_ASPECT_COLOR_BIT);
		v.depthView = create_view(depth, VK_FORMAT_D24_UNORM_S8_UINT, VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);
		create_framebuffer(t, v.passes[MAIN_LOAD], v.depthView);
	}
	else
		create_framebuffer(t, v.passes[COLOR_LOAD], 0);
	t->set = create_set(t, sampler);
}

/* Only sampled. */
static void create_texture(Target* t, unsigned w, unsigned h, VkFormat format, VkComponentMapping channels, VkSampler sampler)
{
	t->w = w; t->h = h; t->kind = PASS_COLOR; t->layout = VK_IMAGE_LAYOUT_UNDEFINED;
	t->image = create_image(w, h, format, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
	t->view = create_view(t->image, format, VK_IMAGE_ASPECT_COLOR_BIT, channels);
	t->set = create_set(t, sampler);
}

static void create_passes()
{
	for (int i = 0; i < PASSES; i++)
	{
		const bool main = i <= MAIN_CLEAR, clear = i == MAIN_CLEAR || i == COLOR_CLEAR;
		const bool averaged = main && v.samples != VK_SAMPLE_COUNT_1_BIT;
		VkAttachmentDescription at[3] = {};
		at[0].format = i == SWAP_PASS ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
		at[0].samples = at[1].samples = main ? v.samples : VK_SAMPLE_COUNT_1_BIT;
		at[0].loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : i == SWAP_PASS ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_LOAD;
		at[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		at[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; at[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		at[0].initialLayout = at[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		/* The samples' average, in main's own image. The samples' image never changes layout: its first pass clears it. */
		at[2] = at[0]; at[2].samples = VK_SAMPLE_COUNT_1_BIT; at[2].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		if (averaged && clear) at[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		at[1].format = VK_FORMAT_D24_UNORM_S8_UINT;
		at[1].loadOp = at[1].stencilLoadOp = i == MAIN_LOAD ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
#ifdef HOST_VK
		/* HOST_LOSE_STENCIL=1: as on the console with several samples a pixel, a pass begun again finds the stencil empty. */
		if (getenv("HOST_LOSE_STENCIL")) at[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
#endif
		at[1].storeOp = at[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
		at[1].initialLayout = i == MAIN_LOAD ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
		at[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
		VkAttachmentReference color = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
		VkAttachmentReference depth = { 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
		VkAttachmentReference average = { 2, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
		VkSubpassDescription subpass = {};
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1; subpass.pColorAttachments = &color;
		subpass.pResolveAttachments = averaged ? &average : 0;
		subpass.pDepthStencilAttachment = main ? &depth : 0;
		VkRenderPassCreateInfo info = {};
		info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO; info.attachmentCount = averaged ? 3 : main ? 2 : 1;
		info.pAttachments = at; info.subpassCount = 1; info.pSubpasses = &subpass;
		VK(vkCreateRenderPass(v.device, &info, 0, &v.passes[i]));
	}
}

static void create_shaders()
{
	static const struct { const uint32_t* code; unsigned bytes; } fragment[FRAGMENT_SHADERS] = {
		{ psx_0_frag_spirv, PSX_0_FRAG_SPIRV_BYTES }, { psx_1_frag_spirv, PSX_1_FRAG_SPIRV_BYTES },
		{ psx_2_frag_spirv, PSX_2_FRAG_SPIRV_BYTES }, { psx_3_frag_spirv, PSX_3_FRAG_SPIRV_BYTES },
		{ psx_4_frag_spirv, PSX_4_FRAG_SPIRV_BYTES }, { psx_5_frag_spirv, PSX_5_FRAG_SPIRV_BYTES },
		{ psx_6_frag_spirv, PSX_6_FRAG_SPIRV_BYTES }, { quad_0_frag_spirv, QUAD_0_FRAG_SPIRV_BYTES },
		{ quad_1_frag_spirv, QUAD_1_FRAG_SPIRV_BYTES }, { quad_2_frag_spirv, QUAD_2_FRAG_SPIRV_BYTES },
		{ psx_cover_0_frag_spirv, PSX_COVER_0_FRAG_SPIRV_BYTES }, { psx_cover_1_frag_spirv, PSX_COVER_1_FRAG_SPIRV_BYTES },
		{ psx_cover_2_frag_spirv, PSX_COVER_2_FRAG_SPIRV_BYTES }, { psx_7_frag_spirv, PSX_7_FRAG_SPIRV_BYTES } };
	VkShaderModuleCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	info.codeSize = PSX_VERT_SPIRV_BYTES; info.pCode = psx_vert_spirv;
	VK(vkCreateShaderModule(v.device, &info, 0, &v.vertexShaders[0]));
	info.codeSize = QUAD_VERT_SPIRV_BYTES; info.pCode = quad_vert_spirv;
	VK(vkCreateShaderModule(v.device, &info, 0, &v.vertexShaders[1]));
	for (int i = 0; i < FRAGMENT_SHADERS; i++)
	{
		info.codeSize = fragment[i].bytes; info.pCode = fragment[i].code;
		VK(vkCreateShaderModule(v.device, &info, 0, &v.fragmentShaders[i]));
	}
}

static VkPipeline pipeline(int kind, int shader, BlendMode blend, bool depth, bool drawPrim)
{
	VkPipeline* cached = &v.pipelines[kind][shader][blend][depth][drawPrim];
	if (*cached) return *cached;

	const bool cover = shader >= SHADER_COVER && shader < SHADER_TEXTURE, quad = shader >= SHADER_COPY && shader < SHADER_COVER;
	VkPipelineShaderStageCreateInfo stages[2] = {};
	stages[0].sType = stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = v.vertexShaders[quad];
	stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = v.fragmentShaders[shader];
	stages[0].pName = stages[1].pName = "main";

	VkVertexInputBindingDescription binding = { 0, quad ? 16u : (unsigned)sizeof(GrVertex), VK_VERTEX_INPUT_RATE_VERTEX };
	VkVertexInputAttributeDescription attributes[5] = {
		{ 0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0 },
		{ 1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(GrVertex, z) },
		{ 2, 0, VK_FORMAT_R8G8B8A8_USCALED, offsetof(GrVertex, u) },
		{ 3, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(GrVertex, r) },
		{ 4, 0, VK_FORMAT_R8G8B8A8_SSCALED, offsetof(GrVertex, tcx) } };
	VkPipelineVertexInputStateCreateInfo input = {};
	input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	input.vertexBindingDescriptionCount = 1; input.pVertexBindingDescriptions = &binding;
	input.vertexAttributeDescriptionCount = quad ? 1 : 5; input.pVertexAttributeDescriptions = attributes;
	VkPipelineInputAssemblyStateCreateInfo assembly = {};
	assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	assembly.topology = quad ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	VkPipelineViewportStateCreateInfo viewport = {};
	viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewport.viewportCount = viewport.scissorCount = 1;
	VkPipelineRasterizationStateCreateInfo raster = {};
	raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO; raster.lineWidth = 1;
	raster.cullMode = VK_CULL_MODE_NONE; raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
	VkPipelineMultisampleStateCreateInfo samples = {};
	samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO; samples.rasterizationSamples = kind == PASS_MAIN ? v.samples : VK_SAMPLE_COUNT_1_BIT;
	samples.alphaToCoverageEnable = cover;

	/* Primitives drawn alone (DrawPrim) mark the stencil; an ordering table's keep off them. */
	VkPipelineDepthStencilStateCreateInfo ds = {};
	ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	ds.depthTestEnable = ds.depthWriteEnable = depth; ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
	ds.stencilTestEnable = kind == PASS_MAIN && !quad;
	ds.front.failOp = VK_STENCIL_OP_REPLACE;
	ds.front.passOp = ds.front.depthFailOp = drawPrim ? VK_STENCIL_OP_REPLACE : VK_STENCIL_OP_KEEP;
	ds.front.compareOp = drawPrim ? VK_COMPARE_OP_ALWAYS : VK_COMPARE_OP_NOT_EQUAL;
	ds.front.compareMask = ds.front.writeMask = 255; ds.front.reference = 1;
	ds.back = ds.front;

	VkPipelineColorBlendAttachmentState at = {};
	at.colorWriteMask = 15; at.blendEnable = blend != BM_NONE;
	at.srcColorBlendFactor = at.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
	at.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; at.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
	if (blend == BM_AVERAGE)
	{
		at.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; at.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	}
	if (blend == BM_SUBTRACT) at.colorBlendOp = VK_BLEND_OP_REVERSE_SUBTRACT;
	if (blend == BM_ADD_QUATER_SOURCE) at.srcColorBlendFactor = VK_BLEND_FACTOR_CONSTANT_COLOR;
	VkPipelineColorBlendStateCreateInfo cb = {};
	cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO; cb.attachmentCount = 1; cb.pAttachments = &at;
	/* PsyCross's constant: half the source, not the PSX's quarter. */
	for (int i = 0; i < 4; i++) cb.blendConstants[i] = 0.5f;

	const VkDynamicState states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynamic = {};
	dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO; dynamic.dynamicStateCount = 2; dynamic.pDynamicStates = states;
	VkGraphicsPipelineCreateInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO; info.stageCount = 2; info.pStages = stages;
	info.pVertexInputState = &input; info.pInputAssemblyState = &assembly; info.pViewportState = &viewport;
	info.pRasterizationState = &raster; info.pMultisampleState = &samples; info.pDepthStencilState = &ds;
	info.pColorBlendState = &cb; info.pDynamicState = &dynamic; info.layout = v.pipelineLayout;
	info.renderPass = v.passes[kind == PASS_MAIN ? MAIN_LOAD : kind == PASS_COLOR ? COLOR_LOAD : SWAP_PASS];
	VK(vkCreateGraphicsPipelines(v.device, VK_NULL_HANDLE, 1, &info, 0, cached));
	return *cached;
}

/* --------------------------------------------------------------- recording */

static VkCommandBuffer cmd() { return v.slots[v.slot].cmd; }

static void set_layout(Target* t, VkImageLayout layout);
static void end_pass() { if (v.pass) { vkCmdEndRenderPass(cmd()); v.pass = 0; } }

/* Starts the current slot once the GPU has finished what it last held. */
static void begin_commands()
{
	if (v.recording) return;
	Slot* s = &v.slots[v.slot];
	if (s->pending)
	{
		const unsigned from = microseconds();
		VK(vkWaitForFences(v.device, 1, &s->fence, VK_TRUE, UINT64_MAX));
		s_stats.waitUS += microseconds() - from;
		VK(vkResetFences(v.device, 1, &s->fence));
		s->pending = false;
		uint64_t clock[2];
		if (s->timed && vkGetQueryPoolResults(v.device, s->clock, 0, 2, sizeof(clock), clock, sizeof(clock[0]), VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
		{
			const double us = (double)(clock[1] - clock[0]) * v.clockPeriod / 1000;
			s_stats.gpuUS += us;
			if (us > s_stats.gpuLongestUS) s_stats.gpuLongestUS = (unsigned)us;
		}
	}
	if (s->backState)
	{
		/* The pixels this slot copied out: into the CPU's VRAM, bytes as they are. */
		const unsigned char* from = v.backBuffer.map + v.slot * BACK_SIZE * BACK_SIZE * 4;
		for (int y = 0; y < s->backH; y++)
		{
			unsigned char* to = (unsigned char*)&vram[(s->backY + y) * VRAM_WIDTH + s->backX];
			for (int x = 0; x < s->backW; x++)
			{
				to[x * 2] = from[(y * BACK_SIZE + x) * 4];
				to[x * 2 + 1] = from[(y * BACK_SIZE + x) * 4 + 1];
			}
		}
		s->backState = 0;
	}
	VK(vkResetCommandBuffer(s->cmd, 0));
	VkCommandBufferBeginInfo begin = {};
	begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO; begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	VK(vkBeginCommandBuffer(s->cmd, &begin));
	v.recording = true; v.pass = 0;
	/* Outside passes: the console refuses clocks in one drawn in bands. A pool for each slot, or
	 * its reset would wait for the slot before. */
	s->timed = v.clockPeriod > 0;
	if (s->timed)
	{
		vkCmdResetQueryPool(s->cmd, s->clock, 0, 2);
		vkCmdWriteTimestamp(s->cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, s->clock, 0);
	}
	v.vertexCursor = v.uploadCursor = 0;
	v.boundPipeline = 0; v.boundSet = 0; v.pushValid = v.scissorValid = false; v.boundVertices = ~0u;

	if (v.backWanted == 1)
	{
		/* Drawn by the slot before, so that this copy hardly waits for the GPU. */
		v.backWanted = 0;
		s->backState = 1; s->backX = v.backX; s->backY = v.backY; s->backW = v.backW; s->backH = v.backH;
		set_layout(&v.back, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
		VkBufferImageCopy region = {};
		region.bufferOffset = v.slot * BACK_SIZE * BACK_SIZE * 4;
		region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; region.imageSubresource.layerCount = 1;
		region.imageExtent.width = region.imageExtent.height = BACK_SIZE; region.imageExtent.depth = 1;
		vkCmdCopyImageToBuffer(s->cmd, v.back.image, v.back.layout, v.backBuffer.buffer, 1, &region);
	}
}

/* Hands the slot to the GPU, without waiting, and moves on to the next. */
static void submit()
{
	if (!v.recording) return;
	Slot* s = &v.slots[v.slot];
	end_pass();
	if (s->timed) vkCmdWriteTimestamp(s->cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, s->clock, 1);
	VK(vkEndCommandBuffer(s->cmd));
	VkSubmitInfo info = {};
	info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO; info.commandBufferCount = 1; info.pCommandBuffers = &s->cmd;
	const unsigned from = microseconds();
	VK(vkQueueSubmit(v.queue, 1, &info, s->fence));
	s_stats.submitUS += microseconds() - from;
	s->pending = true; v.recording = false;
	v.slot = (v.slot + 1) % SLOTS;
	if (v.backWanted) v.backWanted--;
	s_stats.submits++;
}

static void set_layout(Target* t, VkImageLayout layout)
{
	if (t->layout == layout) return;
	begin_commands(); end_pass();
	VkImageMemoryBarrier barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	barrier.srcAccessMask = barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
	barrier.oldLayout = t->layout; barrier.newLayout = layout;
	barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = t->image; barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	barrier.subresourceRange.levelCount = barrier.subresourceRange.layerCount = 1;
	vkCmdPipelineBarrier(cmd(), VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, 0, 0, 0, 1, &barrier);
	t->layout = layout;
}

/* Draws into t, sampling from. */
static void begin_pass(Target* t, Target* from, bool clear)
{
	begin_commands();
	if (v.pass == t && !clear && from->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) return;
	end_pass();
	set_layout(from, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	set_layout(t, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

	int pass = t->kind == PASS_SWAP ? SWAP_PASS : clear ? COLOR_CLEAR : COLOR_LOAD;
	VkClearValue clears[2] = {};
	clears[1].depthStencil.depth = 1;
	if (t == &v.main)
	{
		pass = v.clearColor ? MAIN_CLEAR : v.clearDepth ? MAIN_CLEAR_DEPTH : MAIN_LOAD;
		for (int i = 0; i < 3; i++) clears[0].color.float32[i] = v.clearRGB[i];
		v.clearColor = v.clearDepth = false;
	}
	VkRenderPassBeginInfo begin = {};
	begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO; begin.renderPass = v.passes[pass];
	begin.framebuffer = t->framebuffer; begin.renderArea.extent.width = t->w; begin.renderArea.extent.height = t->h;
	begin.clearValueCount = t == &v.main ? 2 : 1; begin.pClearValues = clears;
	vkCmdBeginRenderPass(cmd(), &begin, VK_SUBPASS_CONTENTS_INLINE);
	v.pass = t; v.scissorValid = false;
	s_stats.passes++;
}

static void bind(VkPipeline p, VkDescriptorSet set, const Push* push, unsigned vertices, const VkRect2D* view, const VkRect2D* scissor)
{
	VkCommandBuffer c = cmd();
	if (v.boundPipeline != p) { vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, p); v.boundPipeline = p; }
	if (v.boundSet != set) { vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, v.pipelineLayout, 0, 1, &set, 0, 0); v.boundSet = set; }
	if (!v.pushValid || memcmp(&v.push, push, sizeof(Push)))
	{
		vkCmdPushConstants(c, v.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Push), push);
		v.push = *push; v.pushValid = true;
	}
	if (v.boundVertices != vertices)
	{
		VkDeviceSize offset = vertices;
		vkCmdBindVertexBuffers(c, 0, 1, &v.vertices.buffer, &offset); v.boundVertices = vertices;
	}
	if (!v.scissorValid)
	{
		VkViewport viewport = { (float)view->offset.x, (float)view->offset.y, (float)view->extent.width, (float)view->extent.height, 0, 1 };
		vkCmdSetViewport(c, 0, 1, &viewport);
	}
	if (!v.scissorValid || memcmp(&v.boundScissor, scissor, sizeof(*scissor)))
	{
		vkCmdSetScissor(c, 0, 1, scissor); v.boundScissor = *scissor; v.scissorValid = true;
	}
}

static VkRect2D rect2d(int x, int y, int w, int h)
{
	VkRect2D r = { { x, y }, { (uint32_t)w, (uint32_t)h } };
	return r;
}

/* Copies a part of from, in texels, over a rectangle of to. */
static void draw_quad(Target* to, int x, int y, int w, int h, Target* from, float sx, float sy, float sw, float sh, int shader, VkDescriptorSet set = VK_NULL_HANDLE)
{
	begin_pass(to, from, false);
	Push push = {};
	push.a[0] = sx / from->w; push.a[1] = sy / from->h; push.a[2] = sw / from->w; push.a[3] = sh / from->h;
	const VkRect2D area = rect2d(x, y, w, h);
	v.scissorValid = false;
	bind(pipeline(to->kind, shader, BM_NONE, false, false), set != VK_NULL_HANDLE ? set : from->set, &push, SLOTS * VERTEX_BYTES, &area, &area);
	vkCmdDraw(cmd(), 4, 1, 0, 0);
	v.scissorValid = false;		/* the next draw sets its own viewport */
}

/* ------------------------------------------------------------------- start */

static void create_device()
{
	const char* instanceExtensions[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME };
	const char* deviceExtensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
#ifdef HOST_VK
	const unsigned extensions = 0;
#else
	const unsigned extensions = 1;
#endif
	VkApplicationInfo app = {};
	app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO; app.pApplicationName = "REDRIVER2"; app.apiVersion = VK_API_VERSION_1_0;
	VkInstanceCreateInfo instance = {};
	instance.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; instance.pApplicationInfo = &app;
	instance.enabledExtensionCount = extensions * 2; instance.ppEnabledExtensionNames = instanceExtensions;
	VK(vkCreateInstance(&instance, 0, &v.instance));
	uint32_t count = 1;
	VkResult found = vkEnumeratePhysicalDevices(v.instance, &count, &v.physical);
	if (!count || (found != VK_SUCCESS && found != VK_INCOMPLETE)) vk_check(VK_ERROR_INITIALIZATION_FAILED, "vkEnumeratePhysicalDevices");
	float priority = 1;
	VkDeviceQueueCreateInfo queue = {};
	queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO; queue.queueCount = 1; queue.pQueuePriorities = &priority;
	VkDeviceCreateInfo device = {};
	device.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO; device.queueCreateInfoCount = 1; device.pQueueCreateInfos = &queue;
	device.enabledExtensionCount = extensions; device.ppEnabledExtensionNames = deviceExtensions;
	VK(vkCreateDevice(v.physical, &device, 0, &v.device));
	vkGetDeviceQueue(v.device, 0, 0, &v.queue);

	VkPhysicalDeviceProperties properties;
	vkGetPhysicalDeviceProperties(v.physical, &properties);
	VkQueueFamilyProperties family = {};
	count = 1;
	vkGetPhysicalDeviceQueueFamilyProperties(v.physical, &count, &family);
	v.clockPeriod = family.timestampValidBits ? properties.limits.timestampPeriod : 0;
}

/* The pictures shown: the console's swapchain, or two images to save on a PC. */
static void create_swapchain()
{
	VkImage images[3];
#ifdef HOST_VK
	v.swapCount = 2;
	for (unsigned i = 0; i < v.swapCount; i++)
		images[i] = create_image(RENDER_W, RENDER_H, VK_FORMAT_B8G8R8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
	create_buffer(&v.shot, RENDER_W * RENDER_H * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
#else
	uint32_t count = 1;
	VkDisplayPropertiesKHR display;
	VK(vkGetPhysicalDeviceDisplayPropertiesKHR(v.physical, &count, &display));
	count = 1;
	VkDisplayModePropertiesKHR mode;
	VK(vkGetDisplayModePropertiesKHR(v.physical, display.display, &count, &mode));
	VkDisplaySurfaceCreateInfoKHR surface = {};
	surface.sType = VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR; surface.displayMode = mode.displayMode;
	surface.transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR; surface.alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;
	surface.imageExtent.width = RENDER_W; surface.imageExtent.height = RENDER_H;
	VK(vkCreateDisplayPlaneSurfaceKHR(v.instance, &surface, 0, &v.surface));
	VkSwapchainCreateInfoKHR swap = {};
	swap.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR; swap.surface = v.surface; swap.minImageCount = 3;
	swap.imageFormat = VK_FORMAT_B8G8R8A8_UNORM; swap.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
	swap.imageExtent = surface.imageExtent; swap.imageArrayLayers = 1; swap.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	swap.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR; swap.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	swap.presentMode = VK_PRESENT_MODE_FIFO_KHR; swap.clipped = VK_TRUE;
	VK(vkCreateSwapchainKHR(v.device, &swap, 0, &v.swapchain));
	v.swapCount = 3;
	VK(vkGetSwapchainImagesKHR(v.device, v.swapchain, &v.swapCount, images));
	VkFenceCreateInfo fence = {};
	fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	VK(vkCreateFence(v.device, &fence, 0, &v.acquireFence));
#endif
	for (unsigned i = 0; i < v.swapCount; i++)
	{
		Target* t = &v.swap[i];
		t->image = images[i]; t->w = RENDER_W; t->h = RENDER_H; t->kind = PASS_SWAP; t->layout = VK_IMAGE_LAYOUT_UNDEFINED;
		t->view = create_view(t->image, VK_FORMAT_B8G8R8A8_UNORM, VK_IMAGE_ASPECT_COLOR_BIT);
		create_framebuffer(t, v.passes[SWAP_PASS], 0);
	}
}

static void mark_dirty(int x, int y, int w, int h);

int Render_Init()
{
	if (v.device) return 1;
#ifndef HOST_VK
	/* A 4:3 output squeezes the 1280x720 picture itself: draw for that shape. */
	VIDEO_MODE video = {};
	VdQueryVideoMode(&video);
	g_windowWidth = video.is_widescreen ? 1280 : 960;
	PsyX_Log_Info("[render] output %ux%u%s\n", (unsigned)video.display_width, (unsigned)video.display_height, video.is_widescreen ? ", 16:9" : ", 4:3");
#endif
	if (g_cfg_antialiasing < 0 || g_cfg_antialiasing > 2) g_cfg_antialiasing = 0;
	v.samples = g_cfg_antialiasing == 2 ? VK_SAMPLE_COUNT_4_BIT : VK_SAMPLE_COUNT_1_BIT;
	create_device();
	create_passes();

	VkCommandPoolCreateInfo pool = {};
	pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO; pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	VK(vkCreateCommandPool(v.device, &pool, 0, &v.pool));
	for (int i = 0; i < SLOTS; i++)
	{
		VkCommandBufferAllocateInfo allocate = {};
		allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO; allocate.commandPool = v.pool;
		allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; allocate.commandBufferCount = 1;
		VK(vkAllocateCommandBuffers(v.device, &allocate, &v.slots[i].cmd));
		VkFenceCreateInfo fence = {};
		fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
		VK(vkCreateFence(v.device, &fence, 0, &v.slots[i].fence));
		VkQueryPoolCreateInfo clock = {};
		clock.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO; clock.queryType = VK_QUERY_TYPE_TIMESTAMP; clock.queryCount = 2;
		if (v.clockPeriod > 0) VK(vkCreateQueryPool(v.device, &clock, 0, &v.slots[i].clock));
	}

	VkDescriptorSetLayoutBinding binding = { 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, 0 };
	VkDescriptorSetLayoutCreateInfo setLayout = {};
	setLayout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO; setLayout.bindingCount = 1; setLayout.pBindings = &binding;
	VK(vkCreateDescriptorSetLayout(v.device, &setLayout, 0, &v.setLayout));
	VkPushConstantRange range = { VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(Push) };
	VkPipelineLayoutCreateInfo layout = {};
	layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO; layout.setLayoutCount = 1; layout.pSetLayouts = &v.setLayout;
	layout.pushConstantRangeCount = 1; layout.pPushConstantRanges = &range;
	VK(vkCreatePipelineLayout(v.device, &layout, 0, &v.pipelineLayout));
	VkDescriptorPoolSize size = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 12 + MAX_TEXTURES };
	VkDescriptorPoolCreateInfo descriptors = {};
	descriptors.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO; descriptors.maxSets = 12 + MAX_TEXTURES;
	descriptors.poolSizeCount = 1; descriptors.pPoolSizes = &size;
	VK(vkCreateDescriptorPool(v.device, &descriptors, 0, &v.descriptors));

	VkSamplerCreateInfo sampler = {};
	sampler.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
	sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	VK(vkCreateSampler(v.device, &sampler, 0, &v.sampler));
	sampler.magFilter = sampler.minFilter = VK_FILTER_LINEAR;
	VK(vkCreateSampler(v.device, &sampler, 0, &v.smoothSampler));
	sampler.magFilter = sampler.minFilter = VK_FILTER_NEAREST;
	/* Pages and CLUTs wrap around VRAM's edges. */
	sampler.addressModeU = sampler.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
	VK(vkCreateSampler(v.device, &sampler, 0, &v.vramSampler));

	create_target(&v.main, RENDER_W, RENDER_H, PASS_MAIN, v.sampler);
	v.smoothMain = create_set(&v.main, v.smoothSampler);
	create_target(&v.off, OFF_W, OFF_H, PASS_COLOR, v.sampler);
	create_target(&v.vram, VRAM_WIDTH, VRAM_HEIGHT, PASS_COLOR, v.vramSampler);
	create_target(&v.back, BACK_SIZE, BACK_SIZE, PASS_COLOR, v.sampler);
	create_target(&v.movie, MOVIE_W, MOVIE_H, PASS_COLOR, v.smoothSampler);
	/* As large as VRAM, whose size the shaders know. */
	create_texture(&v.pages, VRAM_WIDTH, VRAM_HEIGHT, VK_FORMAT_R8G8_UNORM, VkComponentMapping(), v.vramSampler);

	create_buffer(&v.vertices, SLOTS * VERTEX_BYTES + 64, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false);
	create_buffer(&v.uploads, SLOTS * UPLOAD_BYTES, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false);
	create_buffer(&v.backBuffer, SLOTS * BACK_SIZE * BACK_SIZE * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
	static const float strip[4][4] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } };
	memcpy(v.vertices.map + SLOTS * VERTEX_BYTES, strip, sizeof(strip));

	create_swapchain();
	create_shaders();
	if (FILE* f = fopen("render_check.txt", "rb")) { s_check.on = true; fclose(f); }
	v.clearColor = v.clearDepth = true;
	mark_dirty(0, 0, VRAM_WIDTH, VRAM_HEIGHT);
	PsyX_Log_Info("[render] Vulkan renderer ready, %dx%d, antialiasing %d\n", RENDER_W, RENDER_H, g_cfg_antialiasing);
	return 1;
}

/* ------------------------------------------------------------------- check */

/* With a file render_check.txt beside the game: once uploads have stopped for a
 * second, compares the GPU's VRAM with the CPU's outside the picture, logs what
 * differs, sends that again, and saves the picture as check_N.ppm. */

static void mark_dirty(int x, int y, int w, int h);

static void read_image(Target* t)
{
	set_layout(t, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	VkBufferImageCopy region = {};
	region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; region.imageSubresource.layerCount = 1;
	region.imageExtent.width = t->w; region.imageExtent.height = t->h; region.imageExtent.depth = 1;
	vkCmdCopyImageToBuffer(cmd(), t->image, t->layout, s_check.buffer.buffer, 1, &region);
	submit();
	VK(vkQueueWaitIdle(v.queue));
}

static void check()
{
	if (!s_check.on || s_check.done >= 16 || ++s_check.idle != 25) return;
	const int n = s_check.done++;
	if (!s_check.buffer.map) create_buffer(&s_check.buffer, RENDER_W * RENDER_H * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
	begin_commands();
	read_image(&v.vram);
	const RECT16& f = v.frameRect;
	int blocks = 0, told = 0;
	for (int y = 0; y < VRAM_HEIGHT; y += 8)
		for (int x = 0; x < VRAM_WIDTH; x += 64)
		{
			int wrong = 0; unsigned gpu = 0, cpu = 0, px = 0, py = 0;
			for (int j = y; j < y + 8; j++)
				for (int i = x; i < x + 64; i++)
				{
					if (v.frameValid && i >= f.x && i < f.x + f.w && j >= f.y && j < f.y + f.h) continue;
					const unsigned char* a = s_check.buffer.map + (j * VRAM_WIDTH + i) * 4;
					const unsigned char* b = (const unsigned char*)&vram[j * VRAM_WIDTH + i];
					if (a[0] == b[0] && a[1] == b[1]) continue;
					if (!wrong++) { gpu = a[0] | a[1] << 8; cpu = b[0] | b[1] << 8; px = i; py = j; }
				}
			if (!wrong) continue;
			blocks++;
			if (told++ < 24) PsyX_Log_Info("[check] %d: %d wrong pixels in 64x8 at %d,%d, first %u,%u: GPU %04x, CPU %04x\n", n, wrong, x, y, px, py, gpu, cpu);
			mark_dirty(x, y, 64, 8);
		}
	PsyX_Log_Info("[check] %d: %d blocks of 64x8 differ; picture at %d,%d %dx%d\n", n, blocks, f.x, f.y, f.w, f.h);

	begin_commands();
	read_image(&v.main);
	char name[32];
	sprintf(name, "check_%d.ppm", n);
	if (FILE* file = fopen(name, "wb"))
	{
		static unsigned char row[RENDER_W * 3];
		fprintf(file, "P6\n%d %d\n255\n", RENDER_W, RENDER_H);
		for (int y = 0; y < RENDER_H; y++)
		{
			const unsigned char* p = s_check.buffer.map + y * RENDER_W * 4;
			for (int x = 0; x < RENDER_W; x++, p += 4) { row[x * 3] = p[0]; row[x * 3 + 1] = p[1]; row[x * 3 + 2] = p[2]; }
			fwrite(row, 1, sizeof(row), file);
		}
		fclose(file);
	}
}

/* -------------------------------------------------------------------- VRAM */

static int area(const Rect& r) { return (r.x1 - r.x0) * (r.y1 - r.y0); }
static Rect join(const Rect& a, const Rect& b)
{
	Rect r = { a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0, a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1 };
	return r;
}

/* Rectangles close enough to cost less together go as one. A join also sends
 * what lies between them from the CPU's copy: harmless, unless the GPU drew there. */
static bool gpu_owned(const Rect& r)
{
	const RECT16& f = v.frameRect;
	return v.frameValid && r.x0 < f.x + f.w && r.x1 > f.x && r.y0 < f.y + f.h && r.y1 > f.y;
}

static void mark_dirty(int x, int y, int w, int h)
{
	Rect r = { x, y, x + w, y + h };
	for (int i = 0; i < v.dirtyCount;)
	{
		const Rect both = join(r, v.dirty[i]);
		const bool contained = area(both) == area(r) || area(both) == area(v.dirty[i]);
		if (contained || (area(both) <= area(r) + area(v.dirty[i]) + 4096 && !gpu_owned(both)))
		{
			r = both; v.dirty[i] = v.dirty[--v.dirtyCount]; i = 0;
		}
		else i++;
	}
	if (v.dirtyCount == MAX_DIRTY) r = join(r, v.dirty[--v.dirtyCount]);
	v.dirty[v.dirtyCount++] = r;
}

/* Clips a copy to VRAM. False if nothing is left. */
static bool clip_vram(int& x, int& y, int& w, int& h)
{
	if (x < 0 || y < 0 || x >= VRAM_WIDTH || y >= VRAM_HEIGHT) return false;
	if (w > VRAM_WIDTH - x) w = VRAM_WIDTH - x;
	if (h > VRAM_HEIGHT - y) h = VRAM_HEIGHT - y;
	return w > 0 && h > 0;
}

/* Room for rows to send, as a linear texture's: 4 KB aligned, else the console's CPU does the copy. */
static unsigned upload_room(unsigned bytes)
{
	begin_commands();
	if (v.uploadCursor + bytes > UPLOAD_BYTES) { submit(); begin_commands(); }
	const unsigned offset = v.slot * UPLOAD_BYTES + v.uploadCursor;
	v.uploadCursor += bytes;
	s_stats.uploads++; s_stats.uploadKB += bytes / 1024;
	return offset;
}

static void upload(Target* t, int x, int y, unsigned w, unsigned h, unsigned pitch, unsigned offset)
{
	set_layout(t, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	VkBufferImageCopy region = {};
	region.bufferOffset = offset; region.bufferRowLength = pitch;
	region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; region.imageSubresource.layerCount = 1;
	region.imageOffset.x = x; region.imageOffset.y = y;
	region.imageExtent.width = w; region.imageExtent.height = h; region.imageExtent.depth = 1;
	vkCmdCopyBufferToImage(cmd(), v.uploads.buffer, t->image, t->layout, 1, &region);
}

void Render_Movie(const unsigned char* rgba, int w, int h)
{
	if (w > MOVIE_W || h > MOVIE_H || w % 64 || h % 8) return;
	const unsigned bytes = (w * h * 4 + 4095) & ~4095, offset = upload_room(bytes);
	memcpy(v.uploads.map + offset, rgba, w * h * 4);
	upload(&v.movie, 0, 0, w, h, w, offset);

	/* On a 4:3 output the TV narrows the 1280x720 picture: g_windowWidth has its real shape. */
	int height = RENDER_H, width = height * w / h;
	if (width > g_windowWidth) { width = g_windowWidth; height = width * h / w; }
	width = width * RENDER_W / g_windowWidth;
	/* Half a texel in, or the last row and column blend with what lies beyond the picture. */
	draw_quad(&v.main, (RENDER_W - width) / 2, (RENDER_H - height) / 2, width, height, &v.movie, 0.5f, 0.5f, w - 1, h - 1, SHADER_COPY);
}

unsigned Render_SetPages(const unsigned short* words, int w, int h)
{
	const unsigned bytes = (w * h * 2 + 4095) & ~4095, offset = upload_room(bytes);
	memcpy(v.uploads.map + offset, words, w * h * 2);
	upload(&v.pages, 0, 0, w, h, w, offset);
	set_layout(&v.pages, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	return PAGES_TEXTURE;
}

extern "C" {

void GR_UpdateVRAM()
{
	for (int i = 0; i < v.dirtyCount; i++)
	{
		/* Widened to the grid of 8 on which the console's GPU can draw the copy: elsewhere
		 * its CPU would do it, reading the image back at 40 MB/s. */
		Rect r = v.dirty[i];
		r.x0 &= ~7; r.y0 &= ~7; r.x1 = (r.x1 + 7) & ~7; r.y1 = (r.y1 + 7) & ~7;
		/* At least 32 rows: Xenos reads a texture of 16 or fewer as if packed with its
		 * mipmaps, 16 rows further on. A palette showed what came after it in memory. */
		if (r.y1 - r.y0 < 32) { r.y0 &= ~31; r.y1 = (r.y1 + 31) & ~31; }
		const unsigned w = r.x1 - r.x0, h = r.y1 - r.y0;
		const unsigned pitch = (w + 63) & ~63, bytes = (pitch * h * 4 + 4095) & ~4095, offset = upload_room(bytes);

		static unsigned row[VRAM_WIDTH];
		for (unsigned y = 0; y < h; y++)
		{
			const unsigned char* from = (const unsigned char*)&vram[(r.y0 + y) * VRAM_WIDTH + r.x0];
			unsigned char* to = (unsigned char*)row;
			for (unsigned x = 0; x < w; x++, from += 2, to += 4) { to[0] = from[0]; to[1] = from[1]; to[2] = 0; to[3] = 255; }
			memcpy(v.uploads.map + offset + y * pitch * 4, row, w * 4);
		}
		upload(&v.vram, r.x0, r.y0, w, h, pitch, offset);
		if (s_check.on && s_check.logged++ < 400) PsyX_Log_Info("[check] upload %d,%d %ux%u from %x\n", r.x0, r.y0, w, h, offset);
		s_check.idle = 0;
	}
	v.dirtyCount = 0;
}

void GR_ClearVRAM(int x, int y, int w, int h, unsigned char r, unsigned char g, unsigned char b)
{
	if (!clip_vram(x, y, w, h)) return;
	const unsigned c = r >> 3 | g >> 3 << 5 | b >> 3 << 10;
	for (int j = 0; j < h; j++)
	{
		unsigned char* p = (unsigned char*)&vram[(y + j) * VRAM_WIDTH + x];
		for (int i = 0; i < w; i++, p += 2) { p[0] = c; p[1] = c >> 8; }
	}
	mark_dirty(x, y, w, h);
}

void GR_CopyVRAM(unsigned short* src, int x, int y, int w, int h, int dst_x, int dst_y)
{
	int stride = w;
	if (!src)
	{
		stride = VRAM_WIDTH;
		if (!clip_vram(x, y, w, h) || !clip_vram(dst_x, dst_y, w, h)) return;
		const Rect from = { x, y, x + w, y + h };
		if (gpu_owned(from))
		{
			if (w > BACK_SIZE || h > BACK_SIZE)
			{
				static bool told;
				if (!told) PsyX_Log_Warning("[render] copy of %dx%d drawn pixels not done\n", w, h);
				told = true;
				return;
			}
			if (v.backWanted) return;	/* one at a time */
			draw_quad(&v.back, 0, 0, w, h, &v.vram, x, y, w, h, SHADER_COPY);
			draw_quad(&v.vram, dst_x, dst_y, w, h, &v.back, 0, 0, w, h, SHADER_COPY);
			v.backWanted = 2; v.backX = dst_x; v.backY = dst_y; v.backW = w; v.backH = h;
			return;
		}
		src = vram;
	}
	else if (!clip_vram(dst_x, dst_y, w, h)) return;

	src += x + y * stride;
	for (int i = 0; i < h; i++) memmove(&vram[(dst_y + i) * VRAM_WIDTH + dst_x], src + i * stride, w * 2);
	mark_dirty(dst_x, dst_y, w, h);
}

void GR_ReadVRAM(unsigned short* dst, int x, int y, int dst_w, int dst_h)
{
	int w = dst_w, h = dst_h;
	if (!clip_vram(x, y, w, h)) return;
	for (int i = 0; i < h; i++) memcpy(dst + i * dst_w, &vram[(y + i) * VRAM_WIDTH + x], w * 2);
}

void GR_ReadFramebufferDataToVRAM() {}

void GR_SaveVRAM(const char* name, int, int, int, int, int)
{
	FILE* f = fopen(name, "wb");
	if (!f) return;
	const unsigned char header[18] = { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, VRAM_WIDTH >> 8, 0, VRAM_HEIGHT >> 8, 16, 0x20 };
	fwrite(header, 1, sizeof(header), f);
	fwrite(vram, 2, VRAM_WIDTH * VRAM_HEIGHT, f);
	fclose(f);
}

/* ------------------------------------------------------------------- state */

/* The high-resolution texts, kept until the end. Sent as what they need: fonts are white, 1 byte
 * a pixel for their alpha, and digits grey, 2 bytes. 0 if it can't be: the game does without. */
TextureID GR_CreateRGBATexture(int width, int height, u_char* data)
{
	const unsigned w = width, h = height, count = w * h;
	bool white = true, grey = true;
	for (unsigned i = 0; i < count; i++)
	{
		const u_char* p = data + i * 4;
		grey = grey && p[0] == p[1] && p[1] == p[2];
		white = white && grey && p[0] == 255;
	}
	const unsigned size = white ? 1 : grey ? 2 : 4, bytes = (count * size + 4095) & ~4095;
	if (v.textureCount == MAX_TEXTURES || w > 1024 || h > 1024 || h < 32 || bytes > UPLOAD_BYTES)
	{
		PsyX_Log_Error("[render] texture %ux%u refused\n", w, h);
		return 0;
	}
	const VkComponentSwizzle R = VK_COMPONENT_SWIZZLE_R, G = VK_COMPONENT_SWIZZLE_G, ONE = VK_COMPONENT_SWIZZLE_ONE;
	const VkComponentMapping channels[3] = { { ONE, ONE, ONE, R }, { R, R, R, G }, {} };
	const VkFormat formats[3] = { VK_FORMAT_R8_UNORM, VK_FORMAT_R8G8_UNORM, VK_FORMAT_R8G8B8A8_UNORM };

	Target* t = &v.textures[v.textureCount];
	create_texture(t, w, h, formats[size / 2], channels[size / 2], g_cfg_bilinearFiltering ? v.smoothSampler : v.sampler);

	const unsigned offset = upload_room(bytes);
	u_char* to = v.uploads.map + offset;
	if (size == 4) memcpy(to, data, count * 4);
	else for (unsigned i = 0; i < count; i++)
	{
		if (size == 2) *to++ = data[i * 4];
		*to++ = data[i * 4 + 3];
	}
	upload(t, 0, 0, w, h, w, offset);
	set_layout(t, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
	PsyX_Log_Info("[render] texture %ux%u, %u KB\n", w, h, bytes / 1024);
	return FIRST_TEXTURE + v.textureCount++;
}
void GR_DestroyTexture(TextureID) {}
/* In the units of u and v. */
void GR_SetOverrideTextureSize(int w, int h) { v.textureW = w; v.textureH = h; }
void GR_SetTexture(TextureID texture, TexFormat format) { v.texture = texture; v.format = format; }
void GR_SetBlendMode(BlendMode blend) { v.blend = blend; }
void GR_SetStencilMode(int drawPrim) { v.drawPrim = drawPrim; }
void GR_PushDebugLabel(const char*) {}
void GR_PopDebugLabel() {}

/* The whole picture, as with OpenGL. */
void GR_Clear(int, int, int, int, unsigned char r, unsigned char g, unsigned char b)
{
	if (v.pass == &v.main) end_pass();
	v.clearColor = v.clearDepth = true;
	v.clearRGB[0] = r / 255.0f; v.clearRGB[1] = g / 255.0f; v.clearRGB[2] = b / 255.0f;
}

void GR_SetupClipMode(const RECT16* rect, int enable)
{
	const RECT16& disp = activeDispEnv.disp;
	v.scissorOn = enable && disp.w > 0 && disp.h > 0 && (activeDispEnv.isinter ||
		rect->x - disp.x > 0 || rect->y - disp.y > 0 || rect->w < disp.w - 1 || rect->h < disp.h - 1);
	if (!v.scissorOn) return;

	const float aspect = 1.0f / (PSX_SCREEN_ASPECT * g_windowWidth / g_windowHeight);
	const float left = ((float)(rect->x - disp.x) / disp.w - 0.5f) * aspect + 0.5f;
	const float right = ((float)(rect->x - disp.x + rect->w) / disp.w - 0.5f) * aspect + 0.5f;
	const float top = (float)(rect->y - disp.y) / disp.h, bottom = (float)(rect->y - disp.y + rect->h) / disp.h;
	int x0 = (int)lroundf(left * RENDER_W), x1 = (int)lroundf(right * RENDER_W);
	int y0 = (int)lroundf(top * RENDER_H), y1 = (int)lroundf(bottom * RENDER_H);
	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > RENDER_W) x1 = RENDER_W;
	if (y1 > RENDER_H) y1 = RENDER_H;
	v.scissor = rect2d(x0, y0, x1 > x0 ? x1 - x0 : 0, y1 > y0 ? y1 - y0 : 0);
}

void PsyX_GetPSXWidescreenMappedViewport(struct _RECT16* rect)
{
	const float aspect = (float)g_windowWidth / g_windowHeight;
	rect->w = activeDispEnv.disp.w * aspect * PSX_SCREEN_ASPECT;
	rect->h = activeDispEnv.disp.h;
	rect->x = activeDispEnv.screen.x - (rect->w - activeDispEnv.disp.w) / 2;
	rect->y = activeDispEnv.screen.y;
	rect->w += rect->x;
}

/* GR_Ortho2D and GR_Perspective3D's matrices, y down and depth from 0 to 1. */
static void set_projections()
{
	const float wide = (float)g_windowWidth / g_windowHeight * PSX_SCREEN_ASPECT;
	const float fov = 0.9265f, zNear = 0.25f, zFar = 1000.0f;	/* PsyCross's, "guessed" */
	const float h = cosf(0.5f * fov) / sinf(0.5f * fov);
	const float a = (zFar + zNear) / (zFar - zNear), b = -(2 * zFar * zNear) / (zFar - zNear);
	const Push on = { { 2.0f / wide, 2.0f, 0, 0 }, { h / wide, h, (a + 1) * 0.5f, b * 0.5f } };
	v.onScreen = v.offScreen = on;
	v.offScreen.a[0] = 2.0f;
}

void GR_SetOffscreenState(const RECT16* rect, int enable)
{
	if (enable && v.offscreen && !memcmp(rect, &v.offRect, sizeof(*rect))) return;
	if (!enable && !v.offscreen) return;
	if (v.offscreen)
	{
		const RECT16& r = v.offRect;
		draw_quad(&v.vram, r.x, r.y, r.w, r.h, &v.off, 0, 0, r.w, r.h, SHADER_PACK);
	}
	v.offscreen = enable && rect->x >= 0 && rect->y >= 0 && rect->w > 0 && rect->h > 0 && rect->w <= OFF_W && rect->h <= OFF_H &&
		rect->x + rect->w <= VRAM_WIDTH && rect->y + rect->h <= VRAM_HEIGHT;
	if (!v.offscreen) return;
	v.offRect = *rect;
	begin_pass(&v.off, &v.vram, true);
}

void GR_UpdateVertexBuffer(const GrVertex* vertices, int count)
{
	v.vertexCount = 0;
	if (count <= 0) return;
	if (count > MAX_VERTEX_BUFFER_SIZE) count = MAX_VERTEX_BUFFER_SIZE;
	const unsigned bytes = count * sizeof(GrVertex);
	begin_commands();
	if (v.vertexCursor + bytes > VERTEX_BYTES) { submit(); begin_commands(); }
	v.vertexBase = v.slot * VERTEX_BYTES + v.vertexCursor;
	v.vertexCursor += (bytes + 63) & ~63;
	v.vertexCount = count;
	memcpy(v.vertices.map + v.vertexBase, vertices, bytes);
}

void GR_DrawTriangles(int start, int triangles)
{
	if (triangles <= 0 || start < 0 || start + triangles * 3 > (int)v.vertexCount) return;
	Target* to = v.offscreen ? &v.off : &v.main;
	begin_pass(to, &v.vram, false);
	Target* own = v.texture >= FIRST_TEXTURE && v.texture < FIRST_TEXTURE + v.textureCount ? &v.textures[v.texture - FIRST_TEXTURE] : 0;
	const bool pages = v.texture == PAGES_TEXTURE;
	const bool plain = v.texture == g_whiteTexture || (v.format == TF_32_BIT_RGBA && !pages) || g_dbg_texturelessMode;
	/* Page format 3 is 16-bit too, on a PSX. */
	const int format = pages ? TF_4_BIT : v.format > TF_16_BIT ? TF_16_BIT : v.format;
	/* Outlines cut out in a texture: blended draws use alpha already, so opaque ones only. */
	const bool cover = !plain && to == &v.main && v.samples != VK_SAMPLE_COUNT_1_BIT && v.blend == BM_NONE && g_cfg_bilinearFiltering;
	const int shader = own ? SHADER_TEXTURE : plain ? SHADER_FLAT : cover ? SHADER_COVER + format : format * 2 + (g_cfg_bilinearFiltering != 0);
	const bool depth = to == &v.main && v.blend == BM_NONE && g_cfg_pgxpZBuffer;
	const VkRect2D view = v.offscreen ? rect2d(0, 0, v.offRect.w, v.offRect.h) : rect2d(0, 0, RENDER_W, RENDER_H);
	Push push = v.offscreen ? v.offScreen : v.onScreen;
	if (own) { push.a[2] = 1 / v.textureW; push.a[3] = 1 / v.textureH; }
	bind(pipeline(to->kind, shader, v.blend, depth, v.drawPrim != 0), own ? own->set : pages ? v.pages.set : v.vram.set, &push,
		v.vertexBase, &view, !v.offscreen && v.scissorOn ? &v.scissor : &view);
	vkCmdDraw(cmd(), triangles * 3, 1, start, 0);
	s_stats.draws++; s_stats.triangles += triangles; v.pagesDrawn |= pages;
}

/* ------------------------------------------------------------------ frames */

static char s_inScene;

char PsyX_BeginScene(void)
{
	if (s_inScene) return 0;
	GR_UpdateVRAM();
	set_projections();
	if (v.pass == &v.main) end_pass();
	v.clearDepth = true;
	if (activeDrawEnv.isbg) GR_Clear(0, 0, 0, 0, activeDrawEnv.r0, activeDrawEnv.g0, activeDrawEnv.b0);
	s_inScene = 1;
	return 1;
}

unsigned Render_idleUS;	/* spent by the game waiting for its time; the system adds to it */

static void log_stats()
{
	static unsigned last, lastFrame;
	const unsigned now = microseconds();
	if (s_stats.frames++ && now - lastFrame > s_stats.longestUS) s_stats.longestUS = now - lastFrame;
	lastFrame = now;
	if (!last) last = now;
	if (now - last < 5000000) return;
	const unsigned f = s_stats.frames;
	PsyX_Log_Info("[render] %u frames in %u ms (longest %u us); per frame: %u draws, %u triangles, %u passes, "
		"%u.%u uploads, %u KB, %u us waiting for the GPU, %u us for the display, %u us idle; %u submits; "
		"GPU %u us (longest %u), submitting %u us; %u with the full-screen map\n",
		f, (now - last) / 1000, s_stats.longestUS, s_stats.draws / f, s_stats.triangles / f, s_stats.passes / f,
		s_stats.uploads / f, s_stats.uploads * 10 / f % 10, s_stats.uploadKB / f, s_stats.waitUS / f, s_stats.acquireUS / f, Render_idleUS / f, s_stats.submits,
		(unsigned)(s_stats.gpuUS / f), s_stats.gpuLongestUS, s_stats.submitUS / f, s_stats.pages);
	Render_idleUS = 0;
	memset(&s_stats, 0, sizeof(s_stats));
	last = now;
}

#ifdef HOST_VK
/* HOST_SHOTS="60 120-130 300" writes those frames to $HOST_SHOT_DIR/NAME_00060.ppm. */
static bool shot_wanted(int frame)
{
	const char* p = getenv("HOST_SHOTS");
	while (p && *p)
	{
		char* end;
		long from = strtol(p, &end, 10), to = from;
		if (end == p) break;
		if (*end == '-') to = strtol(end + 1, &end, 10);
		if (frame >= from && frame <= to) return true;
		p = end;
	}
	return false;
}

static void present(Target* t, unsigned)
{
	static int frame;
	const bool save = shot_wanted(++frame);
	if (save)
	{
		set_layout(t, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
		VkBufferImageCopy region = {};
		region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; region.imageSubresource.layerCount = 1;
		region.imageExtent.width = RENDER_W; region.imageExtent.height = RENDER_H; region.imageExtent.depth = 1;
		vkCmdCopyImageToBuffer(cmd(), t->image, t->layout, v.shot.buffer, 1, &region);
	}
	submit();
	if (!save) return;
	VK(vkQueueWaitIdle(v.queue));
	char path[512];
	const char* dir = getenv("HOST_SHOT_DIR"), *name = getenv("HOST_SHOT_NAME");
	snprintf(path, sizeof(path), "%s/%s_%05d.ppm", dir ? dir : ".", name ? name : "shot", frame);
	FILE* f = fopen(path, "wb");
	if (!f) return;
	fprintf(f, "P6\n%d %d\n255\n", RENDER_W, RENDER_H);
	for (int i = 0; i < RENDER_W * RENDER_H; i++)
	{
		const unsigned char* p = v.shot.map + i * 4;
		const unsigned char rgb[3] = { p[2], p[1], p[0] };
		fwrite(rgb, 1, 3, f);
	}
	fclose(f);
}
static unsigned acquire() { static unsigned next; return next++ % v.swapCount; }
#else
static unsigned acquire()
{
	const unsigned from = microseconds();
	uint32_t index = 0;
	VK(vkAcquireNextImageKHR(v.device, v.swapchain, UINT64_MAX, VK_NULL_HANDLE, v.acquireFence, &index));
	VK(vkWaitForFences(v.device, 1, &v.acquireFence, VK_TRUE, UINT64_MAX));
	VK(vkResetFences(v.device, 1, &v.acquireFence));
	s_stats.acquireUS += microseconds() - from;
	return index;
}

static void present(Target* t, unsigned index)
{
	set_layout(t, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
	submit();
	uint32_t image = index;
	VkPresentInfoKHR info = {};
	info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR; info.swapchainCount = 1;
	info.pSwapchains = &v.swapchain; info.pImageIndices = &image;
	VK(vkQueuePresentKHR(v.queue, &info));
}
#endif

/* True if a picture was shown. */
int Render_EndScene()
{
	if (!s_inScene) return 0;
	s_inScene = 0;
	PGXP_ClearCache();
	GR_SetOffscreenState(&v.offRect, 0);
	if (v.clearColor) begin_pass(&v.main, &v.vram, false);	/* a scene that only cleared */

	/* The picture at the display's place in VRAM, for the game to read or sample. */
	int x = activeDispEnv.disp.x, y = activeDispEnv.disp.y, w = activeDispEnv.disp.w, h = activeDispEnv.disp.h;
	if (clip_vram(x, y, w, h))
	{
		draw_quad(&v.vram, x, y, w, h, &v.main, 0, 0, RENDER_W, RENDER_H, SHADER_PACK);
		v.frameRect = activeDispEnv.disp; v.frameRect.w = w; v.frameRect.h = h; v.frameValid = true;
	}
	const unsigned index = acquire();
	const bool smooth = g_cfg_antialiasing == 1;
	draw_quad(&v.swap[index], 0, 0, RENDER_W, RENDER_H, &v.main, 0, 0, RENDER_W, RENDER_H,
		smooth ? SHADER_SMOOTH : SHADER_COPY, smooth ? v.smoothMain : v.main.set);
	present(&v.swap[index], index);
	s_stats.pages += v.pagesDrawn; v.pagesDrawn = false;
	log_stats();
	check();
	return 1;
}

}

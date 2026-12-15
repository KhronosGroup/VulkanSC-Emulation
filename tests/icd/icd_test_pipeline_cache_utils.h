/*
 * Copyright (c) 2024-2025 The Khronos Group Inc.
 * Copyright (c) 2024-2025 RasterGrid Kft.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "icd_test_framework.h"
#include "pcc_builder.h"

#include <spirv-tools/libspirv.h>
#include <mutex>
#include <memory>
#include <vector>
#include <map>
#include <unordered_set>
#include <unordered_map>

struct PipelineStageDesc {
    std::vector<uint32_t> spirv_stages;
};

struct PipelineDesc {
    const char* uuid;
    VkDeviceSize memory_size;
    const char* json;
    std::vector<std::vector<uint32_t>> spirv_stages;
};

struct PipelineCacheDesc {
    std::vector<PipelineDesc> pipelines{};
};

struct PipelinePoolDesc {
    VkDeviceSize size;
    uint32_t count;
};

struct PipelineCacheInfo {
    std::vector<PipelineCacheBuilder> builders{};

    std::vector<PipelinePoolDesc> in_pipeline_pools{};
    std::vector<PipelineCacheDesc> in_pipeline_caches{};

    std::vector<VkPipelinePoolSize> out_pipeline_pool_sizes{};
    std::vector<VkPipelineCacheCreateInfo> out_pipeline_cache_create_info{};

    VkDeviceObjectReservationCreateInfo out_object_reservation_info{};
};

class VkMockShaderModules {
  public:
    VkMockShaderModules(const PipelineCacheInfo& info);
    void VerifyShaderModulesDestroyed();

    std::size_t GetTotalShaderModuleCount() const { return mock_objects_.size(); }

    std::size_t GetShaderModuleCount(uint32_t cache_index, const char* pipeline_uuid) const {
        std::unique_lock lock(mutex_);
        if (cache_index >= per_pipeline_mock_objects_.size()) {
            return 0;
        } else {
            auto it = per_pipeline_mock_objects_[cache_index].find(utils::UUID(pipeline_uuid));
            if (it == per_pipeline_mock_objects_[cache_index].end()) {
                return 0;
            } else {
                return it->second.size();
            }
        }
    }

    VkShaderModule GetShaderModule(uint32_t cache_index, const char* pipeline_uuid, uint32_t stage_index) const {
        std::unique_lock lock(mutex_);
        if (cache_index >= per_pipeline_mock_objects_.size()) {
            return VK_NULL_HANDLE;
        } else {
            auto it = per_pipeline_mock_objects_[cache_index].find(utils::UUID(pipeline_uuid));
            if (it == per_pipeline_mock_objects_[cache_index].end() || stage_index >= it->second.size()) {
                return VK_NULL_HANDLE;
            } else {
                return it->second[stage_index]->handle();
            }
        }
    }

  private:
    mutable std::mutex mutex_;

    struct PipelineStageId {
        uint32_t cache_index;
        uint32_t pipeline_index;
        uint32_t stage_index;
        bool already_created{false};
    };
    std::map<std::vector<uint32_t>, PipelineStageId> spirv_data_to_pipeline_id_map_;
    std::unordered_set<VkShaderModule> mock_objects_;

    // Indexed by cache index, keyed by pipeline UUID, contains array of mock shader module objects
    // NOTE: We only use a shared_ptr here instead of unique_ptr because the MSVC STL does not do the
    // reasonable thing for a C++ spec typo that does not require unordered_map's move constructor
    // to be noexcept (see https://github.com/microsoft/STL/issues/5084)
    std::vector<std::unordered_map<utils::UUID, std::vector<std::shared_ptr<VkMockObject<VkShaderModule>>>>>
        per_pipeline_mock_objects_;
};

std::vector<uint32_t> CompileSPV(const char* spv, const spv_target_env target_env = SPV_ENV_VULKAN_1_2);

void BuildPipelineCaches(PipelineCacheInfo& info);

[[maybe_unused]] static char const kSampleComputePipelineJson[] = R"json(
    {
        "ComputePipelineState": {
            "YcbcrSamplers": [],
            "ImmutableSamplers": [],
            "DescriptorSetLayouts": [],
            "PipelineLayout": {
                "sType": "VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO",
                "pNext": "NULL",
                "flags": 0,
                "setLayoutCount": 0,
                "pSetLayouts": "NULL",
                "pushConstantRangeCount": 0,
                "pPushConstantRanges": "NULL"
            },
            "ComputePipeline": {
                "sType": "VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO",
                "pNext": "NULL",
                "flags": "0",
                "stage": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": "0",
                    "stage": "VK_SHADER_STAGE_COMPUTE_BIT",
                    "module": "",
                    "pName": "main",
                    "pSpecializationInfo": "NULL"
                },
                "layout": "",
                "basePipelineHandle": "",
                "basePipelineIndex": 0
            },
            "ShaderFileNames" :
            [
                {
                    "stage" : "VK_SHADER_STAGE_COMPUTE_BIT",
                    "filename" : "compute.spv"
                }
            ]
        }
    }
)json";

[[maybe_unused]] static char const kSampleComputePipelineJsonWithFeatures[] = R"json(
    {
        "ComputePipelineState": {
            "YcbcrSamplers": [],
            "ImmutableSamplers": [],
            "DescriptorSetLayouts": [],
            "PipelineLayout": {
                "sType": "VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO",
                "pNext": "NULL",
                "flags": 0,
                "setLayoutCount": 0,
                "pSetLayouts": "NULL",
                "pushConstantRangeCount": 0,
                "pPushConstantRanges": "NULL"
            },
            "ComputePipeline": {
                "sType": "VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO",
                "pNext": "NULL",
                "flags": "0",
                "stage": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": "0",
                    "stage": "VK_SHADER_STAGE_COMPUTE_BIT",
                    "module": "",
                    "pName": "main",
                    "pSpecializationInfo": "NULL"
                },
                "layout": "",
                "basePipelineHandle": "",
                "basePipelineIndex": 0
            },
            "ShaderFileNames" :
            [
                {
                    "stage" : "VK_SHADER_STAGE_COMPUTE_BIT",
                    "filename" : "compute.spv"
                }
            ],
            "PhysicalDeviceFeatures" : 
            {
                "sType" : "VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2",
                "pNext":
                {
                    "sType" : "VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES",
                    "pNext" : "NULL",
                    "samplerMirrorClampToEdge" : "VK_FALSE",
                    "drawIndirectCount" : "VK_FALSE",
                    "storageBuffer8BitAccess" : "VK_FALSE",
                    "uniformAndStorageBuffer8BitAccess" : "VK_FALSE",
                    "storagePushConstant8" : "VK_FALSE",
                    "shaderBufferInt64Atomics" : "VK_FALSE",
                    "shaderSharedInt64Atomics" : "VK_FALSE",
                    "shaderFloat16" : "VK_FALSE",
                    "shaderInt8" : "VK_FALSE",
                    "descriptorIndexing" : "VK_FALSE",
                    "shaderInputAttachmentArrayDynamicIndexing" : "VK_FALSE",
                    "shaderUniformTexelBufferArrayDynamicIndexing" : "VK_FALSE",
                    "shaderStorageTexelBufferArrayDynamicIndexing" : "VK_FALSE",
                    "shaderUniformBufferArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderSampledImageArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderStorageBufferArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderStorageImageArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderInputAttachmentArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderUniformTexelBufferArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderStorageTexelBufferArrayNonUniformIndexing" : "VK_FALSE",
                    "descriptorBindingUniformBufferUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingSampledImageUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingStorageImageUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingStorageBufferUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingUniformTexelBufferUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingStorageTexelBufferUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingUpdateUnusedWhilePending" : "VK_FALSE",
                    "descriptorBindingPartiallyBound" : "VK_FALSE",
                    "descriptorBindingVariableDescriptorCount" : "VK_FALSE",
                    "runtimeDescriptorArray" : "VK_FALSE",
                    "samplerFilterMinmax" : "VK_FALSE",
                    "scalarBlockLayout" : "VK_FALSE",
                    "imagelessFramebuffer" : "VK_FALSE",
                    "uniformBufferStandardLayout" : "VK_FALSE",
                    "shaderSubgroupExtendedTypes" : "VK_FALSE",
                    "separateDepthStencilLayouts" : "VK_FALSE",
                    "hostQueryReset" : "VK_FALSE",
                    "timelineSemaphore" : "VK_TRUE",
                    "bufferDeviceAddress" : "VK_FALSE",
                    "bufferDeviceAddressCaptureReplay" : "VK_FALSE",
                    "bufferDeviceAddressMultiDevice" : "VK_FALSE",
                    "vulkanMemoryModel" : "VK_FALSE",
                    "vulkanMemoryModelDeviceScope" : "VK_FALSE",
                    "vulkanMemoryModelAvailabilityVisibilityChains" : "VK_FALSE",
                    "shaderOutputViewportIndex" : "VK_FALSE",
                    "shaderOutputLayer" : "VK_FALSE",
                    "subgroupBroadcastDynamicId" : "VK_FALSE"
                },
                "features": 
                {
                    "robustBufferAccess" : "VK_FALSE",
                    "fullDrawIndexUint32" : "VK_FALSE",
                    "imageCubeArray" : "VK_FALSE",
                    "independentBlend" : "VK_FALSE",
                    "geometryShader" : "VK_FALSE",
                    "tessellationShader" : "VK_FALSE",
                    "sampleRateShading" : "VK_FALSE",
                    "dualSrcBlend" : "VK_FALSE",
                    "logicOp" : "VK_FALSE",
                    "multiDrawIndirect" : "VK_FALSE",
                    "drawIndirectFirstInstance" : "VK_FALSE",
                    "depthClamp" : "VK_FALSE",
                    "depthBiasClamp" : "VK_FALSE",
                    "fillModeNonSolid" : "VK_FALSE",
                    "depthBounds" : "VK_FALSE",
                    "wideLines" : "VK_FALSE",
                    "largePoints" : "VK_FALSE",
                    "alphaToOne" : "VK_FALSE",
                    "multiViewport" : "VK_FALSE",
                    "samplerAnisotropy" : "VK_FALSE",
                    "textureCompressionETC2" : "VK_FALSE",
                    "textureCompressionASTC_LDR" : "VK_FALSE",
                    "textureCompressionBC" : "VK_FALSE",
                    "occlusionQueryPrecise" : "VK_FALSE",
                    "pipelineStatisticsQuery" : "VK_FALSE",
                    "vertexPipelineStoresAndAtomics" : "VK_FALSE",
                    "fragmentStoresAndAtomics" : "VK_FALSE",
                    "shaderTessellationAndGeometryPointSize" : "VK_FALSE",
                    "shaderImageGatherExtended" : "VK_FALSE",
                    "shaderStorageImageExtendedFormats" : "VK_FALSE",
                    "shaderStorageImageMultisample" : "VK_FALSE",
                    "shaderStorageImageReadWithoutFormat" : "VK_FALSE",
                    "shaderStorageImageWriteWithoutFormat" : "VK_FALSE",
                    "shaderUniformBufferArrayDynamicIndexing" : "VK_FALSE",
                    "shaderSampledImageArrayDynamicIndexing" : "VK_FALSE",
                    "shaderStorageBufferArrayDynamicIndexing" : "VK_FALSE",
                    "shaderStorageImageArrayDynamicIndexing" : "VK_FALSE",
                    "shaderClipDistance" : "VK_FALSE",
                    "shaderCullDistance" : "VK_FALSE",
                    "shaderFloat64" : "VK_FALSE",
                    "shaderInt64" : "VK_FALSE",
                    "shaderInt16" : "VK_FALSE",
                    "shaderResourceResidency" : "VK_FALSE",
                    "shaderResourceMinLod" : "VK_FALSE",
                    "sparseBinding" : "VK_FALSE",
                    "sparseResidencyBuffer" : "VK_FALSE",
                    "sparseResidencyImage2D" : "VK_FALSE",
                    "sparseResidencyImage3D" : "VK_FALSE",
                    "sparseResidency2Samples" : "VK_FALSE",
                    "sparseResidency4Samples" : "VK_FALSE",
                    "sparseResidency8Samples" : "VK_FALSE",
                    "sparseResidency16Samples" : "VK_FALSE",
                    "sparseResidencyAliased" : "VK_FALSE",
                    "variableMultisampleRate" : "VK_FALSE",
                    "inheritedQueries" : "VK_FALSE"
                }        
            } 
        },
        "EnabledExtensions" :
        [
            "VK_EXT_debug_utils"
        ]
    }
)json";

[[maybe_unused]] static char const kSampleGraphicsPipelineJson[] = R"json(
    {
        "GraphicsPipelineState": {
            "Renderpass": {
                "sType": "VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO",
                "pNext":"NULL",
                "flags": "0",
                "attachmentCount": 0,
                "pAttachments": [],
                "subpassCount": 1,
                "pSubpasses": [
                    {
                        "flags": "0",
                        "pipelineBindPoint": "VK_PIPELINE_BIND_POINT_GRAPHICS",
                        "inputAttachmentCount": 0,
                        "pInputAttachments": "NULL",
                        "colorAttachmentCount" : 0,
                        "pColorAttachments": "NULL",
                        "pResolveAttachments": "NULL",
                        "pDepthStencilAttachment": "NULL",
                        "preserveAttachmentCount": 0,
                        "pPreserveAttachments": "NULL"
                    }
                ],
                "dependencyCount": 0,
                "pDependencies": "NULL"
            },
            "YcbcrSamplers": [],
            "ImmutableSamplers": [],
            "DescriptorSetLayouts": [],
            "PipelineLayout": {
                "sType": "VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO",
                "pNext": "NULL",
                "flags": 0,
                "setLayoutCount": 0,
                "pSetLayouts": "NULL",
                "pushConstantRangeCount": 0,
                "pPushConstantRanges": "NULL"
            },
            "GraphicsPipeline": {
                "sType": "VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO",
                "pNext": "NULL",
                "flags": "0",
                "stageCount": 2,
                "pStages": [
                    {
                        "sType": "VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO",
                        "pNext": "NULL",
                        "flags": "0",
                        "stage": "VK_SHADER_STAGE_VERTEX_BIT",
                        "module": "",
                        "pName": "main",
                        "pSpecializationInfo": "NULL"
                    },
                    {
                        "sType": "VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO",
                        "pNext": "NULL",
                        "flags": "0",
                        "stage": "VK_SHADER_STAGE_FRAGMENT_BIT",
                        "module": "",
                        "pName": "main",
                        "pSpecializationInfo": "NULL"
                    }
                ],
                "pVertexInputState": "NULL",
                "pInputAssemblyState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": 0,
                    "topology": "VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST",
                    "primitiveRestartEnable": "VK_FALSE"
                },
                "pTessellationState": "NULL",
                "pViewportState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": 0,
                    "viewportCount": 1,
                    "pViewports": "NULL",
                    "scissorCount": 1,
                    "pScissors": "NULL"
                },
                "pRasterizationState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO",
                    "pNext":"NULL",
                    "flags": 0,
                    "depthClampEnable": "VK_FALSE",
                    "rasterizerDiscardEnable": "VK_FALSE",
                    "polygonMode": "VK_POLYGON_MODE_FILL",
                    "cullMode": "0",
                    "frontFace": "VK_FRONT_FACE_COUNTER_CLOCKWISE",
                    "depthBiasEnable": "VK_FALSE",
                    "depthBiasConstantFactor" : 0,
                    "depthBiasClamp": 0,
                    "depthBiasSlopeFactor" : 0,
                    "lineWidth": 1
                },
                "pMultisampleState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": 0,
                    "rasterizationSamples": "VK_SAMPLE_COUNT_1_BIT",
                    "sampleShadingEnable": "VK_FALSE",
                    "minSampleShading": 0,
                    "pSampleMask": "NULL",
                    "alphaToCoverageEnable": "VK_FALSE",
                    "alphaToOneEnable": "VK_FALSE"
                },
                "pDepthStencilState": "NULL",
                "pColorBlendState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": "0",
                    "logicOpEnable": "VK_FALSE",
                    "logicOp": "VK_LOGIC_OP_CLEAR",
                    "attachmentCount": 0,
                    "pAttachments": "NULL",
                    "blendConstants": [ 0, 0, 0, 0 ]
                },
                "pDynamicState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": 0,
                    "dynamicStateCount": 2,
                    "pDynamicStates": [
                        "VK_DYNAMIC_STATE_VIEWPORT",
                        "VK_DYNAMIC_STATE_SCISSOR"
                    ]
                },
                "layout": "",
                "renderPass": "",
                "subpass": 0,
                "basePipelineHandle": "",
                "basePipelineIndex": 0
            },
            "ShaderFileNames" :
            [
                {
                    "stage" : "VK_SHADER_STAGE_VERTEX_BIT",
                    "filename" : "vertex.spv"
                },
                {
                    "stage" : "VK_SHADER_STAGE_FRAGMENT_BIT",
                    "filename" : "fragment.spv"
                }
            ]
        }
    }
)json";

[[maybe_unused]] static char const kSampleGraphicsPipelineJsonWithFeatures[] = R"json(
    {
        "GraphicsPipelineState": {
            "Renderpass": {
                "sType": "VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO",
                "pNext":"NULL",
                "flags": "0",
                "attachmentCount": 0,
                "pAttachments": [],
                "subpassCount": 1,
                "pSubpasses": [
                    {
                        "flags": "0",
                        "pipelineBindPoint": "VK_PIPELINE_BIND_POINT_GRAPHICS",
                        "inputAttachmentCount": 0,
                        "pInputAttachments": "NULL",
                        "colorAttachmentCount" : 0,
                        "pColorAttachments": "NULL",
                        "pResolveAttachments": "NULL",
                        "pDepthStencilAttachment": "NULL",
                        "preserveAttachmentCount": 0,
                        "pPreserveAttachments": "NULL"
                    }
                ],
                "dependencyCount": 0,
                "pDependencies": "NULL"
            },
            "YcbcrSamplers": [],
            "ImmutableSamplers": [],
            "DescriptorSetLayouts": [],
            "PipelineLayout": {
                "sType": "VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO",
                "pNext": "NULL",
                "flags": 0,
                "setLayoutCount": 0,
                "pSetLayouts": "NULL",
                "pushConstantRangeCount": 0,
                "pPushConstantRanges": "NULL"
            },
            "GraphicsPipeline": {
                "sType": "VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO",
                "pNext": "NULL",
                "flags": "0",
                "stageCount": 2,
                "pStages": [
                    {
                        "sType": "VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO",
                        "pNext": "NULL",
                        "flags": "0",
                        "stage": "VK_SHADER_STAGE_VERTEX_BIT",
                        "module": "",
                        "pName": "main",
                        "pSpecializationInfo": "NULL"
                    },
                    {
                        "sType": "VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO",
                        "pNext": "NULL",
                        "flags": "0",
                        "stage": "VK_SHADER_STAGE_FRAGMENT_BIT",
                        "module": "",
                        "pName": "main",
                        "pSpecializationInfo": "NULL"
                    }
                ],
                "pVertexInputState": "NULL",
                "pInputAssemblyState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": 0,
                    "topology": "VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST",
                    "primitiveRestartEnable": "VK_FALSE"
                },
                "pTessellationState": "NULL",
                "pViewportState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": 0,
                    "viewportCount": 1,
                    "pViewports": "NULL",
                    "scissorCount": 1,
                    "pScissors": "NULL"
                },
                "pRasterizationState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO",
                    "pNext":"NULL",
                    "flags": 0,
                    "depthClampEnable": "VK_FALSE",
                    "rasterizerDiscardEnable": "VK_FALSE",
                    "polygonMode": "VK_POLYGON_MODE_FILL",
                    "cullMode": "0",
                    "frontFace": "VK_FRONT_FACE_COUNTER_CLOCKWISE",
                    "depthBiasEnable": "VK_FALSE",
                    "depthBiasConstantFactor" : 0,
                    "depthBiasClamp": 0,
                    "depthBiasSlopeFactor" : 0,
                    "lineWidth": 1
                },
                "pMultisampleState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": 0,
                    "rasterizationSamples": "VK_SAMPLE_COUNT_1_BIT",
                    "sampleShadingEnable": "VK_FALSE",
                    "minSampleShading": 0,
                    "pSampleMask": "NULL",
                    "alphaToCoverageEnable": "VK_FALSE",
                    "alphaToOneEnable": "VK_FALSE"
                },
                "pDepthStencilState": "NULL",
                "pColorBlendState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": "0",
                    "logicOpEnable": "VK_FALSE",
                    "logicOp": "VK_LOGIC_OP_CLEAR",
                    "attachmentCount": 0,
                    "pAttachments": "NULL",
                    "blendConstants": [ 0, 0, 0, 0 ]
                },
                "pDynamicState": {
                    "sType": "VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO",
                    "pNext": "NULL",
                    "flags": 0,
                    "dynamicStateCount": 2,
                    "pDynamicStates": [
                        "VK_DYNAMIC_STATE_VIEWPORT",
                        "VK_DYNAMIC_STATE_SCISSOR"
                    ]
                },
                "layout": "",
                "renderPass": "",
                "subpass": 0,
                "basePipelineHandle": "",
                "basePipelineIndex": 0
            },
            "ShaderFileNames" :
            [
                {
                    "stage" : "VK_SHADER_STAGE_VERTEX_BIT",
                    "filename" : "vertex.spv"
                },
                {
                    "stage" : "VK_SHADER_STAGE_FRAGMENT_BIT",
                    "filename" : "fragment.spv"
                }
            ],
            "PhysicalDeviceFeatures" : 
            {
                "sType" : "VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2",
                "pNext":
                {
                    "sType" : "VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES",
                    "pNext" : "NULL",
                    "samplerMirrorClampToEdge" : "VK_FALSE",
                    "drawIndirectCount" : "VK_FALSE",
                    "storageBuffer8BitAccess" : "VK_FALSE",
                    "uniformAndStorageBuffer8BitAccess" : "VK_FALSE",
                    "storagePushConstant8" : "VK_FALSE",
                    "shaderBufferInt64Atomics" : "VK_FALSE",
                    "shaderSharedInt64Atomics" : "VK_FALSE",
                    "shaderFloat16" : "VK_FALSE",
                    "shaderInt8" : "VK_FALSE",
                    "descriptorIndexing" : "VK_FALSE",
                    "shaderInputAttachmentArrayDynamicIndexing" : "VK_FALSE",
                    "shaderUniformTexelBufferArrayDynamicIndexing" : "VK_FALSE",
                    "shaderStorageTexelBufferArrayDynamicIndexing" : "VK_FALSE",
                    "shaderUniformBufferArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderSampledImageArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderStorageBufferArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderStorageImageArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderInputAttachmentArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderUniformTexelBufferArrayNonUniformIndexing" : "VK_FALSE",
                    "shaderStorageTexelBufferArrayNonUniformIndexing" : "VK_FALSE",
                    "descriptorBindingUniformBufferUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingSampledImageUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingStorageImageUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingStorageBufferUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingUniformTexelBufferUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingStorageTexelBufferUpdateAfterBind" : "VK_FALSE",
                    "descriptorBindingUpdateUnusedWhilePending" : "VK_FALSE",
                    "descriptorBindingPartiallyBound" : "VK_FALSE",
                    "descriptorBindingVariableDescriptorCount" : "VK_FALSE",
                    "runtimeDescriptorArray" : "VK_FALSE",
                    "samplerFilterMinmax" : "VK_FALSE",
                    "scalarBlockLayout" : "VK_FALSE",
                    "imagelessFramebuffer" : "VK_FALSE",
                    "uniformBufferStandardLayout" : "VK_FALSE",
                    "shaderSubgroupExtendedTypes" : "VK_FALSE",
                    "separateDepthStencilLayouts" : "VK_FALSE",
                    "hostQueryReset" : "VK_FALSE",
                    "timelineSemaphore" : "VK_TRUE",
                    "bufferDeviceAddress" : "VK_FALSE",
                    "bufferDeviceAddressCaptureReplay" : "VK_FALSE",
                    "bufferDeviceAddressMultiDevice" : "VK_FALSE",
                    "vulkanMemoryModel" : "VK_FALSE",
                    "vulkanMemoryModelDeviceScope" : "VK_FALSE",
                    "vulkanMemoryModelAvailabilityVisibilityChains" : "VK_FALSE",
                    "shaderOutputViewportIndex" : "VK_FALSE",
                    "shaderOutputLayer" : "VK_FALSE",
                    "subgroupBroadcastDynamicId" : "VK_FALSE"
                },
                "features": 
                {
                    "robustBufferAccess" : "VK_FALSE",
                    "fullDrawIndexUint32" : "VK_FALSE",
                    "imageCubeArray" : "VK_FALSE",
                    "independentBlend" : "VK_FALSE",
                    "geometryShader" : "VK_FALSE",
                    "tessellationShader" : "VK_FALSE",
                    "sampleRateShading" : "VK_FALSE",
                    "dualSrcBlend" : "VK_FALSE",
                    "logicOp" : "VK_FALSE",
                    "multiDrawIndirect" : "VK_FALSE",
                    "drawIndirectFirstInstance" : "VK_FALSE",
                    "depthClamp" : "VK_FALSE",
                    "depthBiasClamp" : "VK_FALSE",
                    "fillModeNonSolid" : "VK_FALSE",
                    "depthBounds" : "VK_FALSE",
                    "wideLines" : "VK_FALSE",
                    "largePoints" : "VK_FALSE",
                    "alphaToOne" : "VK_FALSE",
                    "multiViewport" : "VK_FALSE",
                    "samplerAnisotropy" : "VK_FALSE",
                    "textureCompressionETC2" : "VK_FALSE",
                    "textureCompressionASTC_LDR" : "VK_FALSE",
                    "textureCompressionBC" : "VK_FALSE",
                    "occlusionQueryPrecise" : "VK_FALSE",
                    "pipelineStatisticsQuery" : "VK_FALSE",
                    "vertexPipelineStoresAndAtomics" : "VK_FALSE",
                    "fragmentStoresAndAtomics" : "VK_FALSE",
                    "shaderTessellationAndGeometryPointSize" : "VK_FALSE",
                    "shaderImageGatherExtended" : "VK_FALSE",
                    "shaderStorageImageExtendedFormats" : "VK_FALSE",
                    "shaderStorageImageMultisample" : "VK_FALSE",
                    "shaderStorageImageReadWithoutFormat" : "VK_FALSE",
                    "shaderStorageImageWriteWithoutFormat" : "VK_FALSE",
                    "shaderUniformBufferArrayDynamicIndexing" : "VK_FALSE",
                    "shaderSampledImageArrayDynamicIndexing" : "VK_FALSE",
                    "shaderStorageBufferArrayDynamicIndexing" : "VK_FALSE",
                    "shaderStorageImageArrayDynamicIndexing" : "VK_FALSE",
                    "shaderClipDistance" : "VK_FALSE",
                    "shaderCullDistance" : "VK_FALSE",
                    "shaderFloat64" : "VK_FALSE",
                    "shaderInt64" : "VK_FALSE",
                    "shaderInt16" : "VK_FALSE",
                    "shaderResourceResidency" : "VK_FALSE",
                    "shaderResourceMinLod" : "VK_FALSE",
                    "sparseBinding" : "VK_FALSE",
                    "sparseResidencyBuffer" : "VK_FALSE",
                    "sparseResidencyImage2D" : "VK_FALSE",
                    "sparseResidencyImage3D" : "VK_FALSE",
                    "sparseResidency2Samples" : "VK_FALSE",
                    "sparseResidency4Samples" : "VK_FALSE",
                    "sparseResidency8Samples" : "VK_FALSE",
                    "sparseResidency16Samples" : "VK_FALSE",
                    "sparseResidencyAliased" : "VK_FALSE",
                    "variableMultisampleRate" : "VK_FALSE",
                    "inheritedQueries" : "VK_FALSE"
                }        
            }
        },
        "EnabledExtensions" :
        [
            "VK_EXT_debug_utils"
        ]
    }
)json";

[[maybe_unused]] static char const kSampleComputeShaderSpv[] = R"spirv(
            OpCapability Shader
       %1 = OpExtInstImport "GLSL.std.450"
            OpMemoryModel Logical GLSL450
            OpEntryPoint GLCompute %main "main"
            OpExecutionMode %main LocalSize 2 1 1
            OpSource GLSL 450
    %void = OpTypeVoid
       %3 = OpTypeFunction %void
    %main = OpFunction %void None %3
       %5 = OpLabel
            OpReturn
            OpFunctionEnd
)spirv";

[[maybe_unused]] static char const kSampleComputeShaderSpv2[] = R"spirv(
            OpCapability Shader
       %1 = OpExtInstImport "GLSL.std.450"
            OpMemoryModel Logical GLSL450
            OpEntryPoint GLCompute %main "main"
            OpExecutionMode %main LocalSize 4 4 1
            OpSource GLSL 450
    %void = OpTypeVoid
       %3 = OpTypeFunction %void
    %main = OpFunction %void None %3
       %5 = OpLabel
            OpReturn
            OpFunctionEnd
)spirv";

[[maybe_unused]] static char const kSampleVertexShaderSpv[] = R"spirv(
            OpCapability Shader
            OpMemoryModel Logical GLSL450
            OpEntryPoint Vertex %main "main"
            OpSource GLSL 450
    %void = OpTypeVoid
       %3 = OpTypeFunction %void
    %main = OpFunction %void None %3
       %5 = OpLabel
            OpReturn
            OpFunctionEnd
)spirv";

[[maybe_unused]] static char const kSampleVertexShaderSpv2[] = R"spirv(
            OpCapability Shader
            OpCapability ImageBuffer
            OpMemoryModel Logical GLSL450
            OpEntryPoint Vertex %main "main"
            OpSource GLSL 450
    %void = OpTypeVoid
       %3 = OpTypeFunction %void
    %main = OpFunction %void None %3
       %5 = OpLabel
            OpReturn
            OpFunctionEnd
)spirv";

[[maybe_unused]] static char const kSampleFragmentShaderSpv[] = R"spirv(
            OpCapability Shader
            OpMemoryModel Logical GLSL450
            OpEntryPoint Fragment %main "main"
            OpExecutionMode %main OriginUpperLeft
    %void = OpTypeVoid
       %3 = OpTypeFunction %void
    %main = OpFunction %void None %3
       %5 = OpLabel
            OpReturn
            OpFunctionEnd
)spirv";

[[maybe_unused]] static char const kSampleFragmentShaderSpv2[] = R"spirv(
            OpCapability Shader
            OpCapability ImageBuffer
            OpMemoryModel Logical GLSL450
            OpEntryPoint Fragment %main "main"
            OpExecutionMode %main OriginUpperLeft
    %void = OpTypeVoid
       %3 = OpTypeFunction %void
    %main = OpFunction %void None %3
       %5 = OpLabel
            OpReturn
            OpFunctionEnd
)spirv";

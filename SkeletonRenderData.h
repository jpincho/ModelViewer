#pragma once
#include <C_CrossRenderer/CrossRenderer.h>
#include "ModelRenderData.h"

struct SkeletonRenderData
	{
	const struct ModelRenderData *ModelRenderData;
	const struct NodeTree *NodeTree;
	const struct AnimatorData *Animator;
	mat4 InstanceMatrix;
	crRenderCommand SkeletonCommand;
	crShaderBufferHandle SkeletonPositions;
	};

bool BuildSkeletonRenderDataFromNodeTree ( struct SkeletonRenderData *RenderData, const struct NodeTree *NodeTree );
bool BuildSkeletonRenderData ( struct SkeletonRenderData *RenderData, const struct ModelRenderData *InputModelRenderData );
void UpdateSkeletonRenderDataWithCamera ( struct SkeletonRenderData *RenderData, const struct CameraData *Camera );
void UpdateSkeletonRenderData ( struct SkeletonRenderData *RenderData );
void RenderSkeleton ( const struct SkeletonRenderData *RenderData );
void DestroySkeletonRenderData ( struct SkeletonRenderData *RenderData );
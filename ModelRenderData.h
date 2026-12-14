#pragma once
#include <C_CrossRenderer/CrossRenderer.h>
#include "Camera.h"
#include "ResourceLoading/ModelData.h"
#include "BaseTransform.h"
#include "Animator.h"

struct ModelRenderData
	{
	struct MeshRenderData *MeshRenderData;
	unsigned MeshRenderDataCount;
	const struct ModelData *OriginalModelData;
	struct AnimatorData Animator;
	struct AnimationDescriptor *OriginalAnimationDescriptor;
	mat4 InstanceMatrix;
	};

bool BuildModelRenderData ( struct ModelRenderData *RenderData, const struct ModelData *InputModelData );
void DestroyModelRenderData ( struct ModelRenderData *RenderData );
void UpdateModelRenderDataWithTransform ( struct ModelRenderData *RenderData, struct BaseTransform *Transform, const float Scale );
void UpdateModelRenderDataWithCamera ( const struct ModelRenderData *RenderData, struct CameraData *Camera );
bool SetModelRenderDataAnimation ( struct ModelRenderData *RenderData, struct AnimationDescriptor *Animation );
void UpdateModelRenderDataWithAnimationTime ( struct ModelRenderData *RenderData, const double Time );
void RenderModel ( const struct ModelRenderData *RenderData );


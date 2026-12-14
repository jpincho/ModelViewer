#pragma once
#include <C_CrossRenderer/CrossRenderer.h>
#include "Camera.h"
#include "ResourceLoading/MeshData.h"
#include "BaseTransform.h"
#include "Animator.h"

struct MeshRenderData
	{
	const struct MeshData *OriginalMeshData;
	crRenderCommand Command;
	crShaderBufferHandle BoneShaderBuffer;
	unsigned BoneCount;
	};

bool BuildMeshRenderData ( struct MeshRenderData *RenderData, const struct MeshData *InputMeshData );
void DestroyMeshRenderData ( struct MeshRenderData *RenderData );

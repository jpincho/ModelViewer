#pragma once
#include <Platform/Platform.h>
#include <Platform/Array.h>
#include "ResourceLoading/LightDescriptor.h"
#include "ResourceLoading/NodeTree.h"
#include "MeshRenderData.h"
#include "ModelRenderData.h"
#include "SkeletonRenderData.h"
#include "Camera.h"
#include "Animator.h"

BEGIN_C_DECLARATIONS

typedef struct
	{
	unsigned NodeIndex;
	const struct MeshData *MeshData;
	struct MeshRenderData MeshRenderData;
	} NodeMeshPair;

typedef struct
	{
	unsigned NodeIndex;
	struct LightDescriptor Light;
	} NodeLightPair;

struct RenderSceneOptions
	{
	bool Wireframe;
	bool Lighting;
	bool Skeleton;
	};

struct RenderScene
	{
	Array NodeMeshArray;
	Array NodeLightArray;
	struct CameraData *Camera;
	struct NodeTree SceneGraph;
	struct AnimatorData Animator;
	struct SkeletonRenderData SkeletonRenderData;
	struct RenderSceneOptions Options;
	mat4 InstanceMatrix;
	};

void RenderScene_Initialize ( struct RenderScene *Scene );
void RenderScene_Destroy ( struct RenderScene *Scene );
void RenderScene_SetBaseTransform ( struct RenderScene *Scene, struct BaseTransform *Transform, const float Scale );
void RenderScene_SetNodeTree ( struct RenderScene *Scene, const struct NodeTree *NodeTree );
void RenderScene_SetCamera ( struct RenderScene *Scene, struct CameraData *Camera );
void RenderScene_AddLight ( struct RenderScene *Scene, const unsigned NodeIndex, const struct LightDescriptor *Light );
void RenderScene_AddMesh ( struct RenderScene *Scene, const unsigned NodeIndex, const struct MeshData *MeshData );
bool RenderScene_SetAnimation ( struct RenderScene *Scene, const struct AnimationDescriptor *Animation );
void RenderScene_UpdateAnimationTime ( struct RenderScene *Scene, const double Time );
void RenderScene_Render ( struct RenderScene *Scene );

void RenderScene_SetOptions ( struct RenderScene *Scene, const struct RenderSceneOptions Options );
struct RenderSceneOptions RenderScene_GetOptions ( const struct RenderScene *Scene );
END_C_DECLARATIONS
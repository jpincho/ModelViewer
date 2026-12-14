#include "RenderScene.h"
#include <Platform/Logger.h>
#include <stdlib.h>
#include <string.h>

static void DestroyNodeMeshPair ( NodeMeshPair *Pair )
	{
	DestroyMeshRenderData ( &Pair->MeshRenderData );
	}

static void DestroyNodeLightPair ( NodeLightPair *Pair )
	{
	DestroyLightDescriptor ( &Pair->Light );
	}

static bool MeshIsSkinned ( const struct MeshRenderData *MeshData )
	{
	return ( MeshData->BoneCount != 0 ) && ( MeshData->OriginalMeshData != NULL ) && ( MeshData->OriginalMeshData->Bones != NULL );
	}

static void UpdateBoneMatrices ( struct RenderScene *Scene )
	{
	if ( Scene->Animator.InputData.Animation == NULL )
		return;

	for ( size_t Index = 0; Index < Scene->NodeMeshArray.Count; ++Index )
		{
		NodeMeshPair *Pair = ( NodeMeshPair* ) Array_GetPointerToElement ( &Scene->NodeMeshArray, Index );
		struct MeshRenderData *MeshData = &Pair->MeshRenderData;
		if ( ( MeshIsSkinned ( MeshData ) == false ) || ( Pair->NodeIndex >= Scene->SceneGraph.NodeCount ) )
			continue;

		mat4 *BoneMatrices = ( mat4* ) crMapShaderBuffer ( MeshData->BoneShaderBuffer, crShaderBufferMapAccessType_WriteOnly );
		if ( BoneMatrices == NULL )
			{
			LOG_ERROR ( "Failed to map bone shader buffer for writing" );
			continue;
			}
		Animator_FillBoneMatrices ( &Scene->Animator, BoneMatrices, MeshData->BoneCount,
		                            MeshData->OriginalMeshData->Bones, MeshData->OriginalMeshData->BoneCount,
		                            Scene->SceneGraph.NodeWorldMatrices[Pair->NodeIndex] );
		crUnmapShaderBuffer ( MeshData->BoneShaderBuffer );
		}
	}

static void BuildSceneSkeletonRenderData ( struct RenderScene *Scene )
	{
	if ( BuildSkeletonRenderDataFromNodeTree ( &Scene->SkeletonRenderData, &Scene->SceneGraph ) == false )
		return;
	math_mat4_copy ( &Scene->SkeletonRenderData.InstanceMatrix, Scene->InstanceMatrix );
	Scene->SkeletonRenderData.Animator = &Scene->Animator;
	}

static bool GatherRenderCommands ( struct RenderScene *Scene )
	{
	PointerArray_Clear ( &Scene->GatheredRenderCommands );
	if ( PointerArray_EnsureFreeSpace ( &Scene->GatheredRenderCommands, Scene->NodeMeshArray.Count ) == false )
		{
		LOG_ERROR ( "Unable to allocate render command list" );
		return false;
		}

	for ( size_t Index = 0; Index < Scene->NodeMeshArray.Count; ++Index )
		{
		const NodeMeshPair *Pair = ( const NodeMeshPair* ) Array_GetPointerToElement ( &Scene->NodeMeshArray, Index );
		if ( Pair->NodeIndex >= Scene->SceneGraph.NodeCount )
			{
			LOG_ERROR ( "Invalid node index %u for mesh render data", Pair->NodeIndex );
			continue;
			}

		crRenderCommand *Command = ( crRenderCommand* ) &Pair->MeshRenderData.Command;
		const mat4 *NodeWorld = &Scene->SceneGraph.NodeWorldMatrices[Pair->NodeIndex];
		if ( ( Scene->Animator.OutputData.NodeMatrices != NULL ) && ( MeshIsSkinned ( &Pair->MeshRenderData ) == false ) )
			NodeWorld = &Scene->Animator.OutputData.NodeMatrices[Pair->NodeIndex];
		mat4 ModelMatrix;
		math_mat4_multiply ( &ModelMatrix, Scene->InstanceMatrix, *NodeWorld );
		crSetRenderCommandUniformMatrix4Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_ModelMatrix" ), ModelMatrix );

		if ( Scene->Options.Lighting )
			{
			mat3 InvertedModelMatrix;
			math_mat3_from_mat4 ( &InvertedModelMatrix, ModelMatrix );
			math_mat3_invert ( &InvertedModelMatrix, InvertedModelMatrix );
			mat3 NormalMatrix;
			math_mat3_transpose ( &NormalMatrix, InvertedModelMatrix );
			crSetRenderCommandUniformMatrix3Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_NormalMatrix" ), NormalMatrix );
			}
		crSetRenderCommandUniformMatrix4Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_ViewMatrix" ), Scene->Camera->CachedValues.ViewMatrix );
		crSetRenderCommandUniformMatrix4Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_ProjectionMatrix" ), Scene->Camera->CachedValues.ProjectionMatrix );

		if ( PointerArray_AddAtEnd ( &Scene->GatheredRenderCommands, Command ) == false )
			{
			LOG_ERROR ( "Unable to gather scene render commands" );
			PointerArray_Clear ( &Scene->GatheredRenderCommands );
			return false;
			}
		}
	return true;
	}

void RenderScene_Initialize ( struct RenderScene *Scene )
	{
	memset ( Scene, 0, sizeof ( struct RenderScene ) );
	Array_Initialize ( &Scene->NodeMeshArray, sizeof ( NodeMeshPair ) );
	Scene->NodeMeshArray.DefaultDestroyElementCallback = ( Array_DestroyElementCallback ) DestroyNodeMeshPair;
	Array_Initialize ( &Scene->NodeLightArray, sizeof ( NodeLightPair ) );
	Scene->NodeLightArray.DefaultDestroyElementCallback = ( Array_DestroyElementCallback ) DestroyNodeLightPair;
	math_mat4_set_identity_matrix ( &Scene->InstanceMatrix );
	}

void RenderScene_Destroy ( struct RenderScene *Scene )
	{
	if ( Scene == NULL )
		return;
	Array_Destroy ( &Scene->NodeMeshArray );
	Array_Destroy ( &Scene->NodeLightArray );
	Animator_Destroy ( &Scene->Animator );
	NodeTree_Destroy ( &Scene->SceneGraph );
	DestroySkeletonRenderData ( &Scene->SkeletonRenderData );
	PointerArray_Destroy ( &Scene->GatheredRenderCommands );
	}

void RenderScene_SetBaseTransform ( struct RenderScene *Scene, struct BaseTransform *Transform, const float Scale )
	{
	if ( ( Scene == NULL ) || ( Transform == NULL ) || ( Scale == 0.0f ) )
		return;

	mat4 GlobalMatrix;
	BaseTransform_GetTransformationMatrix ( Transform, &GlobalMatrix );

	mat4 ScaleMatrix;
	math_mat4_set_scale_matrix ( &ScaleMatrix, ( vec3 ) { Scale, Scale, Scale } );
	math_mat4_multiply ( &Scene->InstanceMatrix, ScaleMatrix, GlobalMatrix );
	math_mat4_copy ( &Scene->SkeletonRenderData.InstanceMatrix, Scene->InstanceMatrix );
	}

void RenderScene_SetNodeTree ( struct RenderScene *Scene, const struct NodeTree *NodeTree )
	{
	RenderScene_Destroy ( Scene );
	NodeTree_Copy ( &Scene->SceneGraph, NodeTree );
	if ( Scene->Options.Skeleton )
		BuildSceneSkeletonRenderData ( Scene );
	}

void RenderScene_AddLight ( struct RenderScene *Scene, const unsigned NodeIndex, const struct LightDescriptor *Light )
	{
	if ( ( Scene == NULL ) || ( Light == NULL ) )
		return;
	if ( NodeIndex >= Scene->SceneGraph.NodeCount )
		{
		LOG_ERROR ( "Invalid NodeIndex %u for adding light. Scene has only %u nodes.", NodeIndex, Scene->SceneGraph.NodeCount );
		return;
		}

	NodeLightPair Pair = { 0 };
	Pair.NodeIndex = NodeIndex;
	CopyLightDescriptor ( &Pair.Light, Light );
	if ( ( Light->LightName != NULL ) && ( Pair.Light.LightName == NULL ) )
		{
		LOG_ERROR ( "Unable to copy light '%s' into scene", Light->LightName );
		return;
		}
	if ( Array_AddAtEnd ( &Scene->NodeLightArray, &Pair ) == false )
		{
		DestroyLightDescriptor ( &Pair.Light );
		LOG_ERROR ( "Unable to add light to scene" );
		}
	}

void RenderScene_AddMesh ( struct RenderScene *Scene, const unsigned NodeIndex, const struct MeshData *MeshData )
	{
	if ( Scene == NULL )
		return;
	if ( Scene->SceneGraph.NodeCount <= NodeIndex )
		{
		LOG_ERROR ( "Invalid NodeIndex %u for adding mesh. Scene has only %u nodes.", NodeIndex, Scene->SceneGraph.NodeCount );
		return;
		}
	if ( MeshData == NULL )
		return;
	NodeMeshPair Pair = { 0 };
	Pair.NodeIndex = NodeIndex;
	Pair.MeshData = MeshData;
	if ( BuildMeshRenderData ( &Pair.MeshRenderData, MeshData ) == false )
		return;
	if ( Array_AddAtEnd ( &Scene->NodeMeshArray, &Pair ) == false )
		{
		DestroyMeshRenderData ( &Pair.MeshRenderData );
		LOG_ERROR ( "Unable to add mesh render data to scene" );
		}
	}

bool RenderScene_SetAnimation ( struct RenderScene *Scene, const struct AnimationDescriptor *Animation )
	{
	if ( ( Scene == NULL ) || ( Animation == NULL ) )
		return false;
	if ( Animator_Setup ( &Scene->Animator, Animation, &Scene->SceneGraph ) == false )
		return false;
	Animator_SetTime ( &Scene->Animator, 0.0f );
	UpdateBoneMatrices ( Scene );
	return true;
	}

void RenderScene_UpdateAnimationTime ( struct RenderScene *Scene, const double Time )
	{
	if ( ( Scene == NULL ) || ( Scene->Animator.InputData.Animation == NULL ) )
		return;
	Animator_SetTime ( &Scene->Animator, ( float ) Time );
	UpdateBoneMatrices ( Scene );
	}

void RenderScene_SetCamera ( struct RenderScene *Scene, struct CameraData *Camera )
	{
	Scene->Camera = Camera;
	RenderScene_UpdateCamera ( Scene, Camera );
	}

void RenderScene_UpdateCamera ( struct RenderScene *Scene, struct CameraData *Camera )
	{
	if ( Scene->GatheredRenderCommands.Count == 0 )
		GatherRenderCommands ( Scene );
	for ( unsigned RenderCommandIndex = 0; RenderCommandIndex < Scene->GatheredRenderCommands.Count; ++RenderCommandIndex )
		{
		crRenderCommand *Command = ( crRenderCommand* ) PointerArray_Get ( &Scene->GatheredRenderCommands, RenderCommandIndex );
		crSetRenderCommandUniformMatrix4Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_ViewMatrix" ), Camera->CachedValues.ViewMatrix );
		crSetRenderCommandUniformMatrix4Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_ProjectionMatrix" ), Camera->CachedValues.ProjectionMatrix );
		}
	}

void RenderScene_Render ( struct RenderScene *Scene )
	{
	// Sanity checks
	if ( Scene == NULL )
		return;

	if ( Scene->Camera == NULL )
		{
		LOG_ERROR ( "Cannot render scene without a camera" );
		return;
		}
	if ( ( Scene->SceneGraph.NodeCount == 0 ) || ( Scene->SceneGraph.Nodes == NULL ) )
		return;

	// Updates
	NodeTree_ComputeWorldMatrices ( &Scene->SceneGraph );
	UpdateCameraMatrices ( Scene->Camera );
	if ( GatherRenderCommands ( Scene ) == true )
		{
		for ( size_t Index = 0; Index < Scene->GatheredRenderCommands.Count; ++Index )
			{
			crRenderCommand *Command = ( crRenderCommand * ) PointerArray_Get ( &Scene->GatheredRenderCommands, Index );
			if ( crRunCommand ( *Command ) == false )
				LOG_ERROR ( "Failed to submit scene render command %zu", Index );
			}
		}
	// Insert code to render skeleton here
	if ( Scene->Options.Skeleton )
		{
		UpdateSkeletonRenderData ( &Scene->SkeletonRenderData );
		UpdateSkeletonRenderDataWithCamera ( &Scene->SkeletonRenderData, Scene->Camera );
		RenderSkeleton ( &Scene->SkeletonRenderData );
		}
	}

void RenderScene_SetOptions ( struct RenderScene *Scene, const struct RenderSceneOptions Options )
	{
	if ( Options.Lighting != Scene->Options.Lighting )
		{
		Scene->Options.Lighting = Options.Lighting;
		}

	if ( Options.Skeleton != Scene->Options.Skeleton )
		{
		Scene->Options.Skeleton = Options.Skeleton;
		if ( Scene->Options.Skeleton )
			{
			if ( Scene->SceneGraph.NodeCount != 0 )
				BuildSceneSkeletonRenderData ( Scene );
			}
		else
			{
			DestroySkeletonRenderData ( &Scene->SkeletonRenderData );
			}
		}

	if ( Options.Wireframe != Scene->Options.Wireframe )
		{
		for ( size_t Index = 0; Index < Scene->NodeMeshArray.Count; ++Index )
			{
			const NodeMeshPair *Pair = ( const NodeMeshPair* ) Array_GetPointerToElement ( &Scene->NodeMeshArray, Index );
			crRenderCommand *Command = ( crRenderCommand* ) &Pair->MeshRenderData.Command;
			if ( Options.Wireframe )
				Command->State.PolygonMode.State = crPolygonMode_Line;
			else
				Command->State.PolygonMode.State = crPolygonMode_Fill;
			}
		LOG_DEBUG ( "Wireframe: %d", Options.Wireframe );
		Scene->Options.Wireframe = Options.Wireframe;
		}
	}

struct RenderSceneOptions RenderScene_GetOptions ( const struct RenderScene * Scene )
	{
	return Scene->Options;
	}

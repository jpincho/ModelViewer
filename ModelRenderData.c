#include "ModelRenderData.h"
#include "ShaderCreator/ShaderCreator.h"
#include <Platform/Logger.h>
#include "Utils.h"
#include "MeshRenderData.h"

bool BuildModelRenderData ( struct ModelRenderData *RenderData, const struct ModelData *InputModelData )
	{
	DestroyModelRenderData ( RenderData );

	// first, count how many meshes I have to draw ( even if there are multiple instances of the same )
	unsigned TotalMeshCount = InputModelData->MeshNodePairCount;
	if ( TotalMeshCount == 0 )
		return false;

	// Ok, now allocate all the render commands to account for these meshes
	RenderData->MeshRenderDataCount = TotalMeshCount;
	RenderData->MeshRenderData = calloc ( TotalMeshCount, sizeof ( struct MeshRenderData ) );
	if ( RenderData->MeshRenderData == NULL )
		{
		DestroyModelRenderData ( RenderData );
		return false;
		}

	// Generate shaders for every mesh
	for ( unsigned Index = 0; Index < RenderData->MeshRenderDataCount; ++Index )
		{
		if ( BuildMeshRenderData ( RenderData->MeshRenderData + Index, InputModelData->Meshes + InputModelData->MeshNodePairs[Index].MeshIndex ) == false )
			return false;
		}

	RenderData->OriginalModelData = InputModelData;
	math_mat4_set_identity_matrix ( &RenderData->InstanceMatrix );
	return true;

OnError:
	DestroyModelRenderData ( RenderData );
	return false;
	}

void DestroyModelRenderData ( struct ModelRenderData *RenderData )
	{
	if ( RenderData->MeshRenderData != NULL )
		{
		for ( unsigned Index = 0; Index < RenderData->MeshRenderDataCount; ++Index )
			{
			DestroyMeshRenderData ( &RenderData->MeshRenderData[Index] );
			}
		}
	SAFE_DEL_C ( RenderData->MeshRenderData );
	Animator_Destroy ( &RenderData->Animator );
	memset ( RenderData, 0, sizeof ( struct ModelRenderData ) );
	}

static bool MeshIsSkinned ( const struct MeshRenderData *MeshData )
	{
	return ( MeshData->BoneCount != 0 ) && ( MeshData->OriginalMeshData != NULL ) && ( MeshData->OriginalMeshData->Bones != NULL );
	}

static void WriteCommandModelMatrix ( crRenderCommand *Command, const mat4 ModelMatrix )
	{
	crSetRenderCommandUniformMatrix4Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_ModelMatrix" ), ModelMatrix );

	mat3 InvertedModelMatrix;
	math_mat3_from_mat4 ( &InvertedModelMatrix, ModelMatrix );
	math_mat3_invert ( &InvertedModelMatrix, InvertedModelMatrix );
	mat3 NormalMatrix;
	math_mat3_transpose ( &NormalMatrix, InvertedModelMatrix );
	crSetRenderCommandUniformMatrix3Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_NormalMatrix" ), NormalMatrix );
	}

// Skinned draws stay on the bind-pose node. The bone palette already contains the animated bones.
// Unskinned draws follow the animated node world, which includes animated ancestors.
static void UpdateCommandModelMatrices ( struct ModelRenderData *RenderData )
	{
	if ( ( RenderData->OriginalModelData == NULL ) || ( RenderData->MeshRenderDataCount == 0 ) || ( RenderData->OriginalModelData->NodeTree.NodeCount == 0 ) )
		return;

	const bool UseAnimatedNodes = RenderData->Animator.OutputData.NodeMatrices != NULL;
	for ( unsigned Index = 0; Index < RenderData->MeshRenderDataCount; ++Index )
		{
		const unsigned NodeIndex = RenderData->OriginalModelData->MeshNodePairs[Index].NodeIndex;
		if ( NodeIndex >= RenderData->OriginalModelData->NodeTree.NodeCount )
			continue;

		const mat4 *NodeWorld = &RenderData->OriginalModelData->NodeTree.NodeWorldMatrices[NodeIndex];
		if ( ( UseAnimatedNodes ) && ( MeshIsSkinned ( &RenderData->MeshRenderData[Index] ) == false ) && ( RenderData->Animator.InputData.NodeTree != NULL ) && ( NodeIndex < RenderData->Animator.InputData.NodeTree->NodeCount ) )
			NodeWorld = &RenderData->Animator.OutputData.NodeMatrices[NodeIndex];

		mat4 ModelMatrix;
		math_mat4_multiply ( &ModelMatrix, RenderData->InstanceMatrix, *NodeWorld );
		WriteCommandModelMatrix ( &RenderData->MeshRenderData[Index].Command, ModelMatrix );
		}
	}

void UpdateModelRenderDataWithTransform ( struct ModelRenderData *RenderData, struct BaseTransform *Transform, const float Scale )
	{
	if ( ( RenderData->OriginalModelData == NULL ) || ( RenderData->MeshRenderDataCount == 0 ) )
		return;
	if ( Transform == NULL )
		return;

	mat4 GlobalMatrix;
	BaseTransform_GetTransformationMatrix ( Transform, &GlobalMatrix );

	mat4 ScaleMatrix;
	math_mat4_set_scale_matrix ( &ScaleMatrix, ( vec3 ) { Scale, Scale, Scale } );
	math_mat4_multiply ( &RenderData->InstanceMatrix, ScaleMatrix, GlobalMatrix );
	UpdateCommandModelMatrices ( RenderData );
	}

void UpdateModelRenderDataWithCamera ( const struct ModelRenderData *RenderData, struct CameraData *Camera )
	{
	if ( ( RenderData->OriginalModelData == NULL ) || ( RenderData->MeshRenderDataCount == 0 ) )
		return;
	if ( Camera == NULL )
		return;

	UpdateCameraMatrices ( Camera );
	for ( unsigned Index = 0; Index < RenderData->MeshRenderDataCount; ++Index )
		{
		crRenderCommand *Command = &RenderData->MeshRenderData[Index].Command;
		crSetRenderCommandUniformMatrix4Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_ViewMatrix" ), Camera->CachedValues.ViewMatrix );
		crSetRenderCommandUniformMatrix4Value ( Command, crGetShaderUniformHandle ( Command->Shader, "u_ProjectionMatrix" ), Camera->CachedValues.ProjectionMatrix );
		}
	}

bool SetModelRenderDataAnimation ( struct ModelRenderData *RenderData, struct AnimationDescriptor *Animation )
	{
	if ( Animator_Setup ( &RenderData->Animator, Animation, &RenderData->OriginalModelData->NodeTree ) == false )
		return false;
	RenderData->OriginalAnimationDescriptor = Animation;
	Animator_SetTime ( &RenderData->Animator, 0.0f );
	UpdateCommandModelMatrices ( RenderData );
	return true;
	}

void UpdateModelRenderDataWithAnimationTime ( struct ModelRenderData *RenderData, const double Time )
	{
	if ( ( RenderData->Animator.InputData.Animation == NULL ) || ( RenderData->OriginalModelData == NULL ) )
		return;
	Animator_SetTime ( &RenderData->Animator, Time );

	const struct ModelData *ModelData = RenderData->OriginalModelData;
	if ( ( ModelData == NULL ) || ( ModelData->NodeTree.NodeCount == 0 ) )
		return;

	for ( unsigned CommandIndex = 0; CommandIndex < RenderData->MeshRenderDataCount; ++CommandIndex )
		{
		struct MeshRenderData *MeshData = &RenderData->MeshRenderData[CommandIndex];
		if ( ( MeshData->BoneCount == 0 ) || ( MeshData->OriginalMeshData->Bones == NULL ) )
			continue;

		const unsigned NodeIndex = ModelData->MeshNodePairs[CommandIndex].NodeIndex;
		if ( NodeIndex >= ModelData->NodeTree.NodeCount )
			continue;

		mat4 *BoneMatrices = crMapShaderBuffer ( MeshData->BoneShaderBuffer, crShaderBufferMapAccessType_WriteOnly );
		if ( BoneMatrices == NULL )
			{
			LOG_ERROR ( "Failed to map bone shader buffer for writing" );
			continue;
			}
		Animator_FillBoneMatrices ( &RenderData->Animator, BoneMatrices, MeshData->BoneCount,
		                            MeshData->OriginalMeshData->Bones, MeshData->OriginalMeshData->BoneCount,
		                            RenderData->OriginalModelData->NodeTree.NodeWorldMatrices[NodeIndex] );

		crUnmapShaderBuffer ( MeshData->BoneShaderBuffer );
		}

	UpdateCommandModelMatrices ( RenderData );
	}


void RenderModel ( const struct ModelRenderData *RenderData )
	{
	for ( unsigned Index = 0; Index < RenderData->MeshRenderDataCount; ++Index )
		{
		crRunCommand ( RenderData->MeshRenderData[Index].Command );
		}
	}

#include "MeshRenderData.h"
#include "ShaderCreator/ShaderCreator.h"
#include <Platform/Logger.h>
#include "Utils.h"

bool BuildMeshRenderData ( struct MeshRenderData *RenderData, const struct MeshData *InputMeshData )
	{
	RenderData->OriginalMeshData = InputMeshData;
	scShaderDefinition ShaderDefs = BuildShaderDefinitionForMeshData ( InputMeshData );
	ShaderDefs.LightModel = scLightModel_Off;
	crShaderHandle Shader = scAssembleShader ( ShaderDefs );
	if ( Shader == crShaderHandle_Invalid )
		{
		LOG_ERROR ( "Unable to assemble shader for mesh" );
		goto OnError;
		}

	crSetRenderCommandShader ( &RenderData->Command, Shader );
	if ( BuildRenderCommandForMeshData ( &RenderData->Command, InputMeshData, Shader ) == false )
		{
		LOG_ERROR ( "Unable to build render command for mesh" );
		goto OnError;
		}

	// If this mesh has bones, create a shader buffer for them
	if ( InputMeshData->BoneCount != 0 )
		{
		const unsigned BoneCount = ShaderDefs.BoneCount;

		crShaderBufferDescriptor Descriptor = { 0 };
		Descriptor.AccessType = crShaderBufferAccessType_Dynamic;
		Descriptor.BufferType = crShaderBufferType_Uniform;
		Descriptor.Data = NULL;
		Descriptor.DataSize = sizeof ( mat4 ) * BoneCount;
		Descriptor.Capacity = sizeof ( mat4 ) * BoneCount;
		RenderData->BoneShaderBuffer = crCreateShaderBuffer ( Descriptor );
		if ( RenderData->BoneShaderBuffer == crShaderBufferHandle_Invalid )
			{
			LOG_ERROR ( "Unable to create bone shader buffer for mesh" );
			goto OnError;
			}
		RenderData->BoneCount = BoneCount;

		mat4 *BoneMatrices = ( mat4* ) crMapShaderBuffer ( RenderData->BoneShaderBuffer, crShaderBufferMapAccessType_WriteOnly );
		if ( BoneMatrices == NULL )
			goto OnError;
		for ( unsigned Index = 0; Index < BoneCount; ++Index )
			math_mat4_set_identity_matrix ( BoneMatrices + Index );
		crUnmapShaderBuffer ( RenderData->BoneShaderBuffer );
		crSetRenderCommandUniformBlockValue ( &RenderData->Command, crGetShaderUniformHandle ( Shader, "u_Bone" ), RenderData->BoneShaderBuffer );
		}
	return true;

OnError:
	DestroyMeshRenderData ( RenderData );
	return false;
	}

void DestroyMeshRenderData ( struct MeshRenderData *RenderData )
	{
	SAFE_DELETE_SHADER_BUFFER ( RenderData->BoneShaderBuffer );
	SAFE_DELETE_SHADER ( RenderData->Command.Shader );
	crDestroyRenderCommand ( &RenderData->Command );
	memset ( RenderData, 0, sizeof ( struct MeshRenderData ) );
	}

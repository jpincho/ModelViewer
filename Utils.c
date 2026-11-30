#include "Utils.h"
#include "ResourceLoading/ThreadedFileLoader.h"
#include <Platform/Logger.h>
#include <float.h>
#include <Platform/Misc.h>
#include <Platform/ArrayUtils.h>

scShaderDefinition BuildShaderDefinitionForMeshData ( const struct MeshData *InputMeshData )
	{
	scShaderDefinition ShaderDefinition = { 0 };

	// Where to get diffuse component from
	if ( ( InputMeshData->Material.Textures[MatTexType_Diffuse].Handle != crTextureHandle_Invalid ) && ( InputMeshData->TexCoordStream.BufferHandle != crShaderBufferHandle_Invalid ) )
		ShaderDefinition.DiffuseSource = scSource_Texture;
	else if ( InputMeshData->Color != crShaderBufferHandle_Invalid )
		ShaderDefinition.DiffuseSource = scSource_Attribute;
	else
		ShaderDefinition.DiffuseSource = scSource_Uniform;

	// Where to get specular component from
	if ( ( InputMeshData->Material.Textures[MatTexType_Specular].Handle != crTextureHandle_Invalid ) && ( InputMeshData->TexCoordStream.BufferHandle != crShaderBufferHandle_Invalid ) )
		ShaderDefinition.SpecularSource = scSource_Texture;
	else if ( InputMeshData->Color != crShaderBufferHandle_Invalid )
		ShaderDefinition.SpecularSource = scSource_Attribute;
	else
		ShaderDefinition.SpecularSource = scSource_Uniform;

	// Where to get shininess component from
	if ( ( InputMeshData->Material.Textures[MatTexType_Shininess].Handle != crTextureHandle_Invalid ) && ( InputMeshData->TexCoordStream.BufferHandle != crShaderBufferHandle_Invalid ) )
		ShaderDefinition.ShininessSource = scSource_Texture;
	else if ( InputMeshData->Shininess != crShaderBufferHandle_Invalid )
		ShaderDefinition.ShininessSource = scSource_Attribute;
	else
		ShaderDefinition.ShininessSource = scSource_Uniform;

	// Where to get emissiveness component from
	if ( ( InputMeshData->Material.Textures[MatTexType_Emissive].Handle != crTextureHandle_Invalid ) && ( InputMeshData->TexCoordStream.BufferHandle != crShaderBufferHandle_Invalid ) )
		ShaderDefinition.EmissivenessSource = scSource_Texture;
	else if ( InputMeshData->Emissive != crShaderBufferHandle_Invalid )
		ShaderDefinition.EmissivenessSource = scSource_Attribute;
	else
		ShaderDefinition.EmissivenessSource = scSource_Uniform;

	// Where to get normal vector from
	if ( ( InputMeshData->Material.Textures[MatTexType_Normal].Handle != crTextureHandle_Invalid ) && ( InputMeshData->TexCoordStream.BufferHandle != crShaderBufferHandle_Invalid ) ) // && (InputMeshData->BitangentStream.BufferHandle!=crShaderBufferHandle_Invalid) && (InputMeshData->TangentStream.BufferHandle != crShaderBufferHandle_Invalid))
		ShaderDefinition.NormalSource = scSource_Texture;
	else if ( InputMeshData->Normal != crShaderBufferHandle_Invalid )
		ShaderDefinition.NormalSource = scSource_Attribute;
	else
		ShaderDefinition.NormalSource = scSource_Off;

	// What lighting algorithm to use
	if ( ShaderDefinition.NormalSource != scSource_Off )
		ShaderDefinition.LightModel = scLightModel_BlinnPhong;
	else
		ShaderDefinition.LightModel = scLightModel_Off;

	// Whether or not to use skinning
	if ( ( InputMeshData->BoneCount != 0 ) && ( InputMeshData->BoneIndexStream.BufferHandle != crShaderBufferHandle_Invalid ) && ( InputMeshData->BoneWeightStream.BufferHandle != crShaderBufferHandle_Invalid ) )
		{
		ShaderDefinition.Skinning = true;
		ShaderDefinition.BoneCount = RoundUpToNearestMultiple ( InputMeshData->BoneCount, 64 );
		}
	return ShaderDefinition;
	}

bool BuildRenderCommandForMeshData ( crRenderCommand *Command, const struct MeshData *InputMeshData, const crShaderHandle Shader )
	{
	Command->IndexBufferStream = InputMeshData->IndexStream;
	Command->InstanceCount = 1;
	Command->Primitive = InputMeshData->Primitive;
	Command->StartVertex = 0;
	Command->VertexCount = InputMeshData->VertexCount;
	Command->InstanceCount = 1;
	crSetRenderStateToDefault ( &Command->State );
	Command->State.Culling.Enabled = true;
	Command->State.DepthTest.Enabled = true;

	crSetRenderCommandShader ( Command, Shader );
	vec4 Diffuse = { InputMeshData->Material.Diffuse.x, InputMeshData->Material.Diffuse.y, InputMeshData->Material.Diffuse.z, 1.0f };
	vec4 Emissive = { InputMeshData->Material.Emissive.x, InputMeshData->Material.Emissive.y, InputMeshData->Material.Emissive.z, 1.0f };
	vec4 Specular = { InputMeshData->Material.Specular.x, InputMeshData->Material.Specular.y, InputMeshData->Material.Specular.z, 1.0f };
	crSetRenderCommandUniformFloat4Value ( Command, crGetShaderUniformHandle ( Shader, scGetStandardMaterialUniformName ( MatTexType_Diffuse ) ), Diffuse );
	crSetRenderCommandUniformFloat4Value ( Command, crGetShaderUniformHandle ( Shader, scGetStandardMaterialUniformName ( MatTexType_Emissive ) ), Emissive );
	crSetRenderCommandUniformFloatValue ( Command, crGetShaderUniformHandle ( Shader, scGetStandardMaterialUniformName ( MatTexType_Shininess ) ), InputMeshData->Material.Shininess );
	crSetRenderCommandUniformFloat4Value ( Command, crGetShaderUniformHandle ( Shader, scGetStandardMaterialUniformName ( MatTexType_Specular ) ), Specular );

	crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_Position ) ), InputMeshData->PositionStream );
	crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_TextureCoordinate ) ), InputMeshData->TexCoordStream );
	crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_Normal ) ), InputMeshData->NormalStream );
	crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_Tangent ) ), InputMeshData->TangentStream );
	crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_Bitangent ) ), InputMeshData->BitangentStream );
	crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_Color ) ), InputMeshData->ColorStream );
	crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_Shininess ) ), InputMeshData->ShininessStream );
	crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_Emissiveness ) ), InputMeshData->EmissiveStream );
	crSetRenderCommandIndexShaderBufferBinding ( Command, InputMeshData->IndexStream );

	for ( unsigned TypeIterator = 0; TypeIterator < MatTexType_Count; ++TypeIterator )
		{
		if ( InputMeshData->Material.Textures[TypeIterator].Handle )
			{
			crSetRenderCommandTextureBinding ( Command, crGetShaderUniformHandle ( Shader, scGetStandardTextureUniformName ( TypeIterator ) ), InputMeshData->Material.Textures[TypeIterator] );
			}
		}

	// Skinning
	if ( ( InputMeshData->BoneCount != 0 ) && ( InputMeshData->BoneIndexStream.BufferHandle != crShaderBufferHandle_Invalid ) && ( InputMeshData->BoneWeightStream.BufferHandle != crShaderBufferHandle_Invalid ) )
		{
		crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_BoneIndex ) ), InputMeshData->BoneIndexStream );
		crSetRenderCommandShaderBufferBinding ( Command, crGetShaderAttributeHandle ( Shader, scGetStandardAttributeName ( scAttribute_BoneWeight ) ), InputMeshData->BoneWeightStream );
		}

	return crSanityCheckRenderCommand ( Command ) == 0;
	}

/*
float CalculateScaleToFit ( const struct AABB BBox, const float CameraDistance, const float VerticalFOV, const float AspectRatio )
{
vec3 Delta = math_subtract_vec3_from_vec3 ( BBox.Max, BBox.Min );
float Radius = 0.5f * math_vec3_length ( Delta );
float HalfVerticalFOV = VerticalFOV * 0.5f;
float HalfHorizontalFOV = atanf ( tanf ( HalfVerticalFOV ) * AspectRatio );

float SmallerFOV = fminf ( HalfVerticalFOV, HalfHorizontalFOV );

return CameraDistance * sinf ( SmallerFOV ) / Radius;
}
*/
float CalculateScaleToFit2 ( const struct AABB BBox, const float CameraDistance, const float VerticalFOV, const float AspectRatio )
	{
	float tan_y = tanf ( VerticalFOV * 0.5f );
	float tan_x = tan_y * AspectRatio;

	float max_scale = FLT_MAX;

	vec3 Corners[8];
	AABB_CalculateCorners ( BBox, Corners );
	for ( int i = 0; i < 8; ++i )
		{
		float x = fabsf ( Corners[i].x );
		float y = fabsf ( Corners[i].y );
		float z = Corners[i].z;

		float dx = x - tan_x * z;
		float dy = y - tan_y * z;

		if ( dx > 0.0f )
			{
			float sx = CameraDistance * tan_x / dx;
			if ( sx < max_scale )
				max_scale = sx;
			}

		if ( dy > 0.0f )
			{
			float sy = CameraDistance * tan_y / dy;
			if ( sy < max_scale )
				max_scale = sy;
			}
		}

	return max_scale == FLT_MAX ? 1.0f : max_scale;
	}

static bool DescriptorAlreadyCopied ( const struct DataFileContentDescriptor *Descriptors, const unsigned DescriptorCount, const char *Filename )
	{
	for ( unsigned Index = 0; Index < DescriptorCount; ++Index )
		{
		if ( ( Descriptors[Index].Filename != NULL ) && ( strcmp ( Descriptors[Index].Filename, Filename ) == 0 ) )
			return true;
		}
	return false;
	}

static void ConvertPathSeparator ( char *Path )
	{
	if ( Path == NULL )
		return;
	char *SlashLocation = strchr ( Path, '\\' );
	while ( SlashLocation != NULL )
		{
		*SlashLocation = '/';
		SlashLocation = strchr ( Path, '\\' );
		}
	}

bool LoadModelFile ( const char *Filename, struct DataFileContentDescriptor **Descriptors, unsigned *DescriptorCount )
	{
	*Descriptors = NULL;
	*DescriptorCount = 0;
	int FileIndex = ThreadedFileLoader_LoadFile ( Filename );
	if ( FileIndex == -1 )
		{
		LOG_ERROR ( "ThreadedFileLoader_LoadFile failed" );
		return false;
		}
	ThreadedFileLoader_WaitUntilAllLoaded();
	ThreadedFileLoader_State State = ThreadedFileLoader_GetFileLoadState ( FileIndex );
	if ( State != HUB_STATE_LOADED_OK )
		{
		LOG_ERROR ( "ThreadedFileLoader_GetFileLoadState returned %u", State );
		return false;
		}

	struct DataFileContentDescriptor *OutputDescriptors = NULL;
	size_t OutputDescriptorCount = 0;
	size_t OutputDescriptorCapacity = 0;

	char *OwningPath = alloca ( strlen ( Filename ) + 1 );
	strcpy ( OwningPath, Filename );
	char *LastSlash = strrchr ( OwningPath, PLATFORM_PATH_SEPARATOR );
	if ( LastSlash != NULL )
		*LastSlash = 0;

	struct DataFileContentDescriptor *ModelFileData = ThreadedFileLoader_GetFileContentDescriptor ( FileIndex );
	if ( ModelFileData == NULL )
		return false;

	if ( Array_EnsureFreeSpace ( ( void ** ) &OutputDescriptors, OutputDescriptorCount, &OutputDescriptorCapacity, sizeof ( *OutputDescriptors ), 1, false ) == false )
		{
		DestroyDataFileContentDescriptor ( ModelFileData );
		free ( ModelFileData );
		goto OnError;
		}
	OutputDescriptors[OutputDescriptorCount] = *ModelFileData;
	free ( ModelFileData );
	ModelFileData = NULL;
	++OutputDescriptorCount;

	char FullTexturePath[1024];

	// Load all external textures that are referenced.. This adds the owning path to the texture names, and loads them all in the background
	for ( unsigned MaterialIndex = 0; MaterialIndex < OutputDescriptors[0].MaterialCount; ++MaterialIndex )
		{
		for ( unsigned Type = 0; Type < MatTexType_Count; ++Type )
			{
			if ( OutputDescriptors[0].Materials[MaterialIndex].Textures[Type].TextureName == NULL ) continue;
			bool TextureIsEmbedded = false;
			for ( unsigned TextureIndex = 0; TextureIndex < OutputDescriptors[0].TextureCount; ++TextureIndex )
				{
				if ( OutputDescriptors[0].Textures[TextureIndex].TextureName == NULL )
					continue;
				if ( strcmp ( OutputDescriptors[0].Textures[TextureIndex].TextureName, OutputDescriptors[0].Materials[MaterialIndex].Textures[Type].TextureName ) == 0 ) // If this texture is an embedded texture, skip searching for it outside
					{
					TextureIsEmbedded = true;
					break;
					}
				}
			if ( TextureIsEmbedded == true )
				continue;
			snprintf ( FullTexturePath, sizeof ( FullTexturePath ), "%s%c%s", OwningPath, PLATFORM_PATH_SEPARATOR, OutputDescriptors[0].Materials[MaterialIndex].Textures[Type].TextureName );
			ConvertPathSeparator ( FullTexturePath );
			ThreadedFileLoader_LoadFile ( FullTexturePath );
			}
		}
	ThreadedFileLoader_WaitUntilAllLoaded();// TODO Wait only for these textures...

	for ( unsigned MaterialIndex = 0; MaterialIndex < OutputDescriptors[0].MaterialCount; ++MaterialIndex )
		{
		for ( unsigned Type = 0; Type < MatTexType_Count; ++Type )
			{
			if ( OutputDescriptors[0].Materials[MaterialIndex].Textures[Type].TextureName == NULL ) continue;
			bool TextureIsEmbedded = false;
			for ( unsigned TextureIndex = 0; TextureIndex < OutputDescriptors[0].TextureCount; ++TextureIndex )
				{
				if ( OutputDescriptors[0].Textures[TextureIndex].TextureName == NULL )
					continue;
				if ( strcmp ( OutputDescriptors[0].Textures[TextureIndex].TextureName, OutputDescriptors[0].Materials[MaterialIndex].Textures[Type].TextureName ) == 0 ) // If this texture is an embedded texture, skip searching for it outside
					{
					TextureIsEmbedded = true;
					break;
					}
				}
			if ( TextureIsEmbedded == true )
				continue;

			// Recreates the full path with which it was loaded
			snprintf ( FullTexturePath, sizeof ( FullTexturePath ), "%s%c%s", OwningPath, PLATFORM_PATH_SEPARATOR, OutputDescriptors[0].Materials[MaterialIndex].Textures[Type].TextureName );
			ConvertPathSeparator ( FullTexturePath );
			if ( DescriptorAlreadyCopied ( OutputDescriptors, OutputDescriptorCount, FullTexturePath ) == true )
				continue;
			// TODO Wait for texture finished loading here
			int TextureFileIndex = ThreadedFileLoader_GetResourceFileIndex ( FullTexturePath );
			if ( TextureFileIndex == -1 )
				{
				LOG_ERROR ( "Unable to find loaded file '%s'", FullTexturePath );
				continue;
				}
			struct DataFileContentDescriptor *TextureFileData = ThreadedFileLoader_GetFileContentDescriptor ( TextureFileIndex );
			if ( ( TextureFileData == NULL ) || ( TextureFileData->TextureCount == 0 ) )
				{
				LOG_ERROR ( "Unexpected texture count for file '%s'", FullTexturePath );
				if ( TextureFileData != NULL )
					{
					DestroyDataFileContentDescriptor ( TextureFileData );
					free ( TextureFileData );
					}
				continue;
				}
			// Restore the original texture name, before it had the full path
			const char *MaterialTextureName = OutputDescriptors[0].Materials[MaterialIndex].Textures[Type].TextureName;
			for ( unsigned TextureIndex = 0; TextureIndex < TextureFileData->TextureCount; ++TextureIndex )
				{
				SAFE_DEL_C ( TextureFileData->Textures[TextureIndex].TextureName );
				if ( MaterialTextureName != NULL )
					TextureFileData->Textures[TextureIndex].TextureName = strdup ( MaterialTextureName );
				}
			// Add this texture to the descriptor array
			if ( Array_EnsureFreeSpace ( ( void ** ) &OutputDescriptors, OutputDescriptorCount, &OutputDescriptorCapacity, sizeof ( *OutputDescriptors ), 1, false ) == false )
				{
				DestroyDataFileContentDescriptor ( TextureFileData );
				free ( TextureFileData );
				goto OnError;
				}
			OutputDescriptors[OutputDescriptorCount] = *TextureFileData;
			memset ( TextureFileData, 0, sizeof ( *TextureFileData ) );
			free ( TextureFileData );
			++OutputDescriptorCount;
			}
		}

	*Descriptors = OutputDescriptors;
	*DescriptorCount = OutputDescriptorCount;
	return true;

OnError:
	for ( unsigned Index = 0; Index < OutputDescriptorCount; ++Index )
		DestroyDataFileContentDescriptor ( &OutputDescriptors[Index] );
	free ( OutputDescriptors );
	return false;
	}

void AdjustToFit ( const struct AABB BBox, struct CameraData *Camera, float *Scale )
	{
	// Center BBox around (0,0,0)
	struct AABB CenteredBBox;
	CenteredBBox.Min = math_subtract_vec3_from_vec3 ( BBox.Max, BBox.Min );
	CenteredBBox.Min = math_multiply_vec3_by_scalar ( CenteredBBox.Min, -0.5f );

	CenteredBBox.Max = math_subtract_vec3_from_vec3 ( BBox.Max, BBox.Min );
	CenteredBBox.Max = math_multiply_vec3_by_scalar ( CenteredBBox.Max, 0.5f );

	float Distance = fabsf ( Camera->Transform.Position.z );
	if ( Distance < 0.01f )
		Distance = 4.0f;
	*Scale = CalculateScaleToFit2 ( CenteredBBox, Distance, Camera->PerspectiveParameters.FOV, Camera->PerspectiveParameters.AspectRatio );
	SetCameraPosition ( Camera, ( vec3 ) { 0.0f, CenteredBBox.Max.y * *Scale, Distance } );
	}

unsigned RoundUpToNearestMultiple ( const unsigned Number, const unsigned Multiple )
	{
	assert ( Multiple );
	return ( ( Number + Multiple - 1 ) / Multiple ) * Multiple;
	}

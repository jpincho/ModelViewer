#include <Platform/Platform.h>
#include "AssimpLoader.h"
#include "MaterialDescriptor.h"
#include "MeshDescriptor.h"
#include "AnimationDescriptor.h"
#include <Platform/Logger.h>
#include <Platform/PointerArray.h>

#include <C_CrossRenderer/CommonLoaders.h>
#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <malloc.h>
#include <math.h>

#if defined (PLATFORM_COMPILER_GNU)
// For fnmatch definition of FNM_CASEFOLD
#define _GNU_SOURCE
#include <fnmatch.h>
#elif defined (PLATFORM_COMPILER_MSVC)
#include <shlwapi.h>
#endif

const unsigned MAX_BONE_WEIGHTS_PER_VERTEX = 4;

static crTextureWrapMode Translate_aiTextureMapMode ( const enum aiTextureMapMode input )
	{
	switch ( input )
		{
		case aiTextureMapMode_Wrap:
			return crTextureWrapMode_Repeat;
		case aiTextureMapMode_Clamp:
			return crTextureWrapMode_ClampToBorder;
		case aiTextureMapMode_Mirror:
			return crTextureWrapMode_MirroredRepeat;
		case aiTextureMapMode_Decal:
		default:
			LOG_ERROR ( "Unhandled aiTextureMapMode" );
			return crTextureWrapMode_Repeat;
		}
	}

static MatTexType Translate_aiTextureType ( const enum aiTextureType input )
	{
	switch ( input )
		{
		case aiTextureType_DIFFUSE:
			return MatTexType_Diffuse;
		case aiTextureType_SPECULAR:
			return MatTexType_Specular;
		case aiTextureType_AMBIENT:
			return MatTexType_Ambient;
		case aiTextureType_EMISSIVE:
			return MatTexType_Emissive;
		case aiTextureType_HEIGHT:
			return MatTexType_Height;
		case aiTextureType_NORMALS:
			return MatTexType_Normal;
		case aiTextureType_SHININESS:
			return MatTexType_Shininess;
		case aiTextureType_OPACITY:
			return MatTexType_Opacity;
		case aiTextureType_DISPLACEMENT:
			return MatTexType_Displacement;
		case aiTextureType_LIGHTMAP:
			return MatTexType_Lightmap;
		case aiTextureType_REFLECTION:
			return MatTexType_Reflection;

		case aiTextureType_BASE_COLOR:
		case aiTextureType_NORMAL_CAMERA:
		case aiTextureType_EMISSION_COLOR:
		case aiTextureType_METALNESS:
		case aiTextureType_DIFFUSE_ROUGHNESS:
		case aiTextureType_AMBIENT_OCCLUSION:

		default:
			return -1;
		};
	}

static crPrimitiveType Translate_aiPrimitiveType ( const enum aiPrimitiveType input )
	{
	switch ( input )
		{
		case aiPrimitiveType_POINT:
			return crPoints;
		case aiPrimitiveType_LINE:
			return crLineList;
		case ( aiPrimitiveType_NGONEncodingFlag | aiPrimitiveType_TRIANGLE ) :
		case aiPrimitiveType_TRIANGLE:
			return crTriangleList;
		default:
			return -1;
		};
	}

static void Translate_aiColor3D ( const struct aiColor3D Input, vec3 *Output )
	{
	Output->x = Input.r;
	Output->y = Input.g;
	Output->z = Input.b;
	}

static enum aiTextureType TranslateMatTexTypeToAssimp ( const MatTexType TextureType )
	{
	switch ( TextureType )
		{
		case MatTexType_Diffuse:
			return aiTextureType_DIFFUSE;
		case MatTexType_Specular:
			return aiTextureType_SPECULAR;
		case MatTexType_Ambient:
			return aiTextureType_AMBIENT;
		case MatTexType_Emissive:
			return aiTextureType_EMISSIVE;
		case MatTexType_Height:
			return aiTextureType_HEIGHT;
		case MatTexType_Normal:
			return aiTextureType_NORMALS;
		case MatTexType_Shininess:
			return aiTextureType_SHININESS;
		case MatTexType_Opacity:
			return aiTextureType_OPACITY;
		case MatTexType_Displacement:
			return aiTextureType_DISPLACEMENT;
		case MatTexType_Lightmap:
			return aiTextureType_LIGHTMAP;
		case MatTexType_Reflection:
			return aiTextureType_REFLECTION;
		case MatTexType_Count:
			break;
		};
	return aiTextureType_NONE;
	}

static enum aiTextureType GetAssimpFallbackTextureType ( const MatTexType TextureType )
	{
	switch ( TextureType )
		{
		case MatTexType_Diffuse:
			return aiTextureType_BASE_COLOR;
		case MatTexType_Normal:
			return aiTextureType_NORMAL_CAMERA;
		case MatTexType_Emissive:
			return aiTextureType_EMISSION_COLOR;
		case MatTexType_Lightmap:
			return aiTextureType_AMBIENT_OCCLUSION;
		default:
			return aiTextureType_NONE;
		}
	}

static void Translate_aiMatrix4x4 ( const struct aiMatrix4x4 input, mat4 *output )
	{
	math_mat4_transpose ( output, * ( ( mat4 * ) &input.a1 ) );
	}

static void Translate_aiVector3D ( const struct aiVector3D input, vec3 *output )
	{
	output->x = input.x;
	output->y = input.y;
	output->z = input.z;
	}

static void Translate_aiQuaternion ( const struct aiQuaternion input, vec4 *output )
	{
	output->x = input.x;
	output->y = input.y;
	output->z = input.z;
	output->w = input.w;
	}

static void CountAssimpNodes ( const struct aiNode *CurrentAssimpNode, unsigned *Count, unsigned *MeshCount )
	{
	if ( CurrentAssimpNode == NULL )
		return;

	++ ( *Count );
	*MeshCount += CurrentAssimpNode->mNumMeshes;
	for ( unsigned index = 0; index < CurrentAssimpNode->mNumChildren; ++index )
		{
		CountAssimpNodes ( CurrentAssimpNode->mChildren[index], Count, MeshCount );
		}
	}

static unsigned LoadAssimpNode ( struct NodeTree *NodeTree, const int ParentIndex, const struct aiNode *CurrentAssimpNode, struct MeshNodePair *Pairs, unsigned *PairCount )
	{
	unsigned NewIndex = NodeTree->NodeCount++;
	NodeTree->Nodes[NewIndex].NodeName = strdup ( CurrentAssimpNode->mName.data );
	NodeTree->Nodes[NewIndex].ParentNode = ParentIndex;
	Translate_aiMatrix4x4 ( CurrentAssimpNode->mTransformation, &NodeTree->Nodes[NewIndex].DefaultTransformationMatrix );
	math_decompose_local_matrix ( NodeTree->Nodes[NewIndex].DefaultTransformationMatrix,
	                              &NodeTree->Nodes[NewIndex].DefaultTranslation,
	                              &NodeTree->Nodes[NewIndex].DefaultOrientation,
	                              &NodeTree->Nodes[NewIndex].DefaultScale );
	for ( unsigned MeshIndex = 0; MeshIndex < CurrentAssimpNode->mNumMeshes; ++MeshIndex )
		{
		Pairs[*PairCount].NodeIndex = NewIndex;
		Pairs[*PairCount].MeshIndex = CurrentAssimpNode->mMeshes[MeshIndex];
		++ ( *PairCount );
		}
	NodeTree->Nodes[NewIndex].ChildNodeCount = CurrentAssimpNode->mNumChildren;
	if ( NodeTree->Nodes[NewIndex].ChildNodeCount != 0 )
		{
		NodeTree->Nodes[NewIndex].ChildNodes = calloc ( NodeTree->Nodes[NewIndex].ChildNodeCount, sizeof ( int ) );
		ASSERT_FAIL ( NodeTree->Nodes[NewIndex].ChildNodes != NULL );
		for ( unsigned ChildNodeIterator = 0; ChildNodeIterator < NodeTree->Nodes[NewIndex].ChildNodeCount; ++ChildNodeIterator )
			{
			unsigned ChildNodeIndex = LoadAssimpNode ( NodeTree, NewIndex, CurrentAssimpNode->mChildren[ChildNodeIterator], Pairs, PairCount );
			NodeTree->Nodes[NewIndex].ChildNodes[ChildNodeIterator] = ChildNodeIndex;
			}
		}

	return NewIndex;
	}

static bool LoadAssimpMaterial ( const struct aiMaterial *AssimpMaterial, struct MaterialDescriptor *Descriptor )
	{
	memset ( Descriptor, 0, sizeof ( struct MaterialDescriptor ) );

	struct aiColor4D AssimpColor4;
	float FloatValue;
	struct aiString AssimpString;
	if ( aiGetMaterialString ( AssimpMaterial, AI_MATKEY_NAME, &AssimpString ) == aiReturn_SUCCESS )
		Descriptor->MaterialName = strdup ( AssimpString.data );
	else
		{
		char GeneratedName[64];
		snprintf ( GeneratedName, sizeof ( GeneratedName ), "Material_%p", ( void * ) AssimpMaterial );
		Descriptor->MaterialName = strdup ( GeneratedName );
		LOG_WARNING ( "WARNING! Generated material name '%s'", GeneratedName );
		}

	if ( aiGetMaterialColor ( AssimpMaterial, AI_MATKEY_COLOR_DIFFUSE, &AssimpColor4 ) == AI_SUCCESS )
		memcpy ( &Descriptor->Diffuse, &AssimpColor4, sizeof ( float ) * 3 );
	if ( aiGetMaterialColor ( AssimpMaterial, AI_MATKEY_COLOR_SPECULAR, &AssimpColor4 ) == AI_SUCCESS )
		memcpy ( &Descriptor->Specular, &AssimpColor4, sizeof ( float ) * 3 );
	if ( aiGetMaterialColor ( AssimpMaterial, AI_MATKEY_COLOR_EMISSIVE, &AssimpColor4 ) == AI_SUCCESS )
		memcpy ( &Descriptor->Emissive, &AssimpColor4, sizeof ( float ) * 3 );
	if ( aiGetMaterialFloat ( AssimpMaterial, AI_MATKEY_SHININESS, &FloatValue ) == AI_SUCCESS )
		Descriptor->Shininess = FloatValue;

	for ( unsigned TextureTypeIterator = 0; TextureTypeIterator < ( unsigned ) MatTexType_Count; ++TextureTypeIterator )
		{
		enum aiTextureType AssimpType = TranslateMatTexTypeToAssimp ( TextureTypeIterator );
		if ( aiGetMaterialString ( AssimpMaterial, AI_MATKEY_TEXTURE ( AssimpType, 0 ), &AssimpString ) != AI_SUCCESS )
			{
			AssimpType = GetAssimpFallbackTextureType ( TextureTypeIterator );
			if ( ( AssimpType == aiTextureType_NONE ) || ( aiGetMaterialString ( AssimpMaterial, AI_MATKEY_TEXTURE ( AssimpType, 0 ), &AssimpString ) != AI_SUCCESS ) )
				continue;
			}
		Descriptor->Textures[TextureTypeIterator].TextureName = strdup ( AssimpString.data );
		int hwrap, vwrap;
		if ( ( aiGetMaterialInteger ( AssimpMaterial, AI_MATKEY_MAPPINGMODE_U ( AssimpType, 0 ), &hwrap ) == AI_SUCCESS ) &&
		        ( aiGetMaterialInteger ( AssimpMaterial, AI_MATKEY_MAPPINGMODE_V ( AssimpType, 0 ), &vwrap ) == AI_SUCCESS ) )
			{
			Descriptor->Textures[TextureTypeIterator].WrapSettings.Horizontal = Translate_aiTextureMapMode ( hwrap );
			Descriptor->Textures[TextureTypeIterator].WrapSettings.Vertical = Translate_aiTextureMapMode ( vwrap );
			}
		}

	LOG_DEBUG ( "Loaded material '%s'", Descriptor->MaterialName );
	return true;
	}

static bool LoadAssimpTexture ( const struct aiTexture *AssimpTexture, crTextureDescriptor *Descriptor )
	{
	memset ( Descriptor, 0, sizeof ( crTextureDescriptor ) );
	Descriptor->Type = crTextureType_Texture2D;
	if ( AssimpTexture->mFilename.length != 0 )
		Descriptor->TextureName = strdup ( AssimpTexture->mFilename.data );
	else
		{
		char GeneratedName[64];
		snprintf ( GeneratedName, sizeof ( GeneratedName ), "Embedded_%p", ( void * ) AssimpTexture );
		Descriptor->TextureName = strdup ( GeneratedName );
		LOG_WARNING ( "WARNING! Generated texture name '%s'", GeneratedName );
		}
	if ( Descriptor->TextureName == NULL )
		return false;

	if ( ( strcmp ( AssimpTexture->achFormatHint, "rgba8888" ) == 0 ) ||
	        ( strcmp ( AssimpTexture->achFormatHint, "argb8888" ) == 0 ) ||
	        ( strcmp ( AssimpTexture->achFormatHint, "rgba5650" ) == 0 ) )
		{
		Descriptor->Data = calloc ( AssimpTexture->mHeight * AssimpTexture->mWidth, sizeof ( struct aiTexel ) );
		if ( Descriptor->Data == NULL )
			{
			crDestroyTextureDescriptor ( Descriptor );
			return false;
			}
		memcpy ( Descriptor->Data, AssimpTexture->pcData, AssimpTexture->mHeight * AssimpTexture->mWidth * sizeof ( struct aiTexel ) );
		Descriptor->Dimensions.x = AssimpTexture->mWidth;
		Descriptor->Dimensions.y = AssimpTexture->mHeight;

		if ( strcmp ( AssimpTexture->achFormatHint, "rgba8888" ) == 0 )
			Descriptor->Format = crPixelFormat_RedGreenBlueAlpha8888;
		else if ( strcmp ( AssimpTexture->achFormatHint, "argb8888" ) == 0 )
			Descriptor->Format = crPixelFormat_AlphaRedGreenBlue8888;
		else
			Descriptor->Format = crPixelFormat_RedGreenBlue565;
		}
	else
		{
		if ( crLoadTextureDescriptorFromMemory ( ( void * ) AssimpTexture->pcData, ( unsigned ) AssimpTexture->mWidth, Descriptor ) == false )
			{
			LOG_ERROR ( "Unable to load embedded texture '%s'", Descriptor->TextureName );
			crDestroyTextureDescriptor ( Descriptor );
			return false;
			}
		}
	LOG_DEBUG ( "Loaded embedded texture '%s'", Descriptor->TextureName );
	return true;
	}

static bool LoadAssimpBone ( const struct aiBone *AssimpBone, struct MeshBone *Descriptor )
	{
	Descriptor->BoneName = strdup ( AssimpBone->mName.data );
	if ( Descriptor->BoneName == NULL )
		return false;
	Descriptor->NodeIndex = -1;
	Translate_aiMatrix4x4 ( AssimpBone->mOffsetMatrix, &Descriptor->ModelToBoneMatrix );
	return true;
	}

static bool LoadAssimpMesh ( const struct aiMesh *AssimpMesh, struct MeshDescriptor *Descriptor )
	{
	memset ( Descriptor, 0, sizeof ( struct MeshDescriptor ) );

	Descriptor->Primitive = Translate_aiPrimitiveType ( AssimpMesh->mPrimitiveTypes );
	if ( Descriptor->Primitive == -1 )
		return false;

	Descriptor->MeshName = strdup ( AssimpMesh->mName.data );
	Descriptor->Positions = calloc ( AssimpMesh->mNumVertices, sizeof ( vec3 ) );
	ASSERT_FAIL ( Descriptor->Positions );
	memcpy ( Descriptor->Positions, AssimpMesh->mVertices, sizeof ( vec3 ) * AssimpMesh->mNumVertices );
	Descriptor->VertexCount = AssimpMesh->mNumVertices;

	if ( ( AssimpMesh->mBitangents != NULL ) && ( AssimpMesh->mTangents != NULL ) )
		{
		Descriptor->Bitangents = calloc ( AssimpMesh->mNumVertices, sizeof ( vec3 ) );
		assert ( Descriptor->Bitangents );
		memcpy ( Descriptor->Bitangents, AssimpMesh->mBitangents, sizeof ( vec3 ) * AssimpMesh->mNumVertices );
		Descriptor->Tangents = calloc ( AssimpMesh->mNumVertices, sizeof ( vec3 ) );
		assert ( Descriptor->Tangents );
		memcpy ( Descriptor->Tangents, AssimpMesh->mTangents, sizeof ( vec3 ) * AssimpMesh->mNumVertices );
		}
	if ( AssimpMesh->mNormals != NULL )
		{
		Descriptor->Normals = calloc ( AssimpMesh->mNumVertices, sizeof ( vec3 ) );
		assert ( Descriptor->Normals );
		memcpy ( Descriptor->Normals, AssimpMesh->mNormals, sizeof ( vec3 ) * AssimpMesh->mNumVertices );
		}
	if ( ( AssimpMesh->mTextureCoords != NULL ) && ( AssimpMesh->mTextureCoords[0] != NULL ) )
		{
		Descriptor->TexCoords = calloc ( AssimpMesh->mNumVertices, sizeof ( vec2 ) );
		assert ( Descriptor->TexCoords );
		for ( unsigned VertexIndex = 0; VertexIndex < AssimpMesh->mNumVertices; ++VertexIndex )
			{
			Descriptor->TexCoords[VertexIndex].x = AssimpMesh->mTextureCoords[0][VertexIndex].x;
			Descriptor->TexCoords[VertexIndex].y = AssimpMesh->mTextureCoords[0][VertexIndex].y;
			}
		}
	if ( ( AssimpMesh->mColors != NULL ) && ( AssimpMesh->mColors[0] != NULL ) )
		{
		Descriptor->Colors = calloc ( AssimpMesh->mNumVertices, sizeof ( vec4 ) );
		assert ( Descriptor->Colors );
		for ( unsigned VertexIndex = 0; VertexIndex < AssimpMesh->mNumVertices; ++VertexIndex )
			{
			Descriptor->Colors[VertexIndex].x = AssimpMesh->mColors[0][VertexIndex].r;
			Descriptor->Colors[VertexIndex].y = AssimpMesh->mColors[0][VertexIndex].g;
			Descriptor->Colors[VertexIndex].z = AssimpMesh->mColors[0][VertexIndex].b;
			Descriptor->Colors[VertexIndex].w = AssimpMesh->mColors[0][VertexIndex].a;
			}
		}

	unsigned VerticesPerFace = 0;
	switch ( Descriptor->Primitive )
		{
		case crTriangleList:
			VerticesPerFace = 3;
			break;
		case crLineList:
			VerticesPerFace = 2;
			break;
		case crPoints:
			VerticesPerFace = 1;
			break;
		}
	if ( ( VerticesPerFace == 0 ) || ( ( size_t ) AssimpMesh->mNumFaces > SIZE_MAX / VerticesPerFace ) )
		return false;
	const size_t IndexCount = ( size_t ) AssimpMesh->mNumFaces * ( size_t ) VerticesPerFace;
	if ( IndexCount > UINT_MAX )
		return false;
	Descriptor->Indices = calloc ( IndexCount, sizeof ( uint32_t ) );
	if ( Descriptor->Indices == NULL )
		return false;
	Descriptor->IndexCount = ( unsigned ) IndexCount;
	unsigned ArrayIndex = 0;
	for ( unsigned FaceIndex = 0; FaceIndex < AssimpMesh->mNumFaces; ++FaceIndex )
		{
		if ( AssimpMesh->mFaces[FaceIndex].mNumIndices != VerticesPerFace )
			return false;
		for ( unsigned VertexIndex = 0; VertexIndex < VerticesPerFace; ++VertexIndex )
			{
			if ( AssimpMesh->mFaces[FaceIndex].mIndices[VertexIndex] >= AssimpMesh->mNumVertices )
				return false;
			Descriptor->Indices[ArrayIndex++] = AssimpMesh->mFaces[FaceIndex].mIndices[VertexIndex];
			}
		}

	if ( AssimpMesh->mNumBones != 0 )
		{
		// Count maximum number of weights per vertex, and total weight. This is just a sanity verification, probably could skip this step...
		unsigned *BoneWeightCountPerVertex = calloc ( AssimpMesh->mNumVertices, sizeof ( unsigned ) );
		float *BoneWeightPerVertex = calloc ( AssimpMesh->mNumVertices, sizeof ( float ) );
		if ( ( BoneWeightCountPerVertex == NULL ) || ( BoneWeightPerVertex == NULL ) )
			{
			SAFE_DEL_C ( BoneWeightCountPerVertex );
			SAFE_DEL_C ( BoneWeightPerVertex );
			return false;
			}

		for ( unsigned BoneIndex = 0; BoneIndex < AssimpMesh->mNumBones; ++BoneIndex )
			{
			struct aiBone *AssimpBone = AssimpMesh->mBones[BoneIndex];
			for ( unsigned WeightIndex = 0; WeightIndex < AssimpBone->mNumWeights; ++WeightIndex )
				{
				const unsigned VertexId = AssimpBone->mWeights[WeightIndex].mVertexId;
				if ( VertexId >= AssimpMesh->mNumVertices )
					continue;
				BoneWeightCountPerVertex[VertexId]++;
				BoneWeightPerVertex[VertexId] += AssimpBone->mWeights[WeightIndex].mWeight;
				}
			}

		for ( unsigned VertexIndex = 0; VertexIndex < AssimpMesh->mNumVertices; ++VertexIndex )
			{
			if ( BoneWeightCountPerVertex[VertexIndex] > MAX_WEIGHTS_PER_VERTEX )
				LOG_ERROR ( "Max weight count per vertex exceeded at vertex %u (%u)", VertexIndex, BoneWeightCountPerVertex[VertexIndex] );
			if ( BoneWeightPerVertex[VertexIndex] > 1.0f )
				LOG_ERROR ( "Max weight per vertex exceeded at vertex %u (%f)", VertexIndex, BoneWeightPerVertex[VertexIndex] );
			}
		SAFE_DEL_C ( BoneWeightCountPerVertex );
		SAFE_DEL_C ( BoneWeightPerVertex );

		// Start loading the Bones
		Descriptor->BoneCount = AssimpMesh->mNumBones;
		Descriptor->Bones = calloc ( Descriptor->BoneCount, sizeof ( struct MeshBone ) );
		Descriptor->BoneWeights = calloc ( AssimpMesh->mNumVertices * MAX_BONE_WEIGHTS_PER_VERTEX, sizeof ( float ) );
		Descriptor->BoneIndices = calloc ( AssimpMesh->mNumVertices * MAX_BONE_WEIGHTS_PER_VERTEX, sizeof ( uint32_t ) );
		unsigned *NextWeightSlot = calloc ( AssimpMesh->mNumVertices, sizeof ( unsigned ) );
		if ( ( Descriptor->Bones == NULL ) || ( Descriptor->BoneWeights == NULL ) || ( Descriptor->BoneIndices == NULL ) || ( NextWeightSlot == NULL ) )
			{
			SAFE_DEL_C ( NextWeightSlot );
			return false;
			}
		for ( unsigned BoneIndex = 0; BoneIndex < AssimpMesh->mNumBones; ++BoneIndex )
			{
			struct aiBone *AssimpBone = AssimpMesh->mBones[BoneIndex];
			if ( LoadAssimpBone ( AssimpBone, Descriptor->Bones + BoneIndex ) == false )
				{
				SAFE_DEL_C ( NextWeightSlot );
				return false;
				}

			for ( unsigned WeightIndex = 0; WeightIndex < AssimpBone->mNumWeights; ++WeightIndex )
				{
				const struct aiVertexWeight *CurrentAssimpVertexWeight = &AssimpBone->mWeights[WeightIndex];
				if ( CurrentAssimpVertexWeight->mVertexId >= Descriptor->VertexCount )
					{
					LOG_ERROR ( "Bone weight vertex id %u is out of range", CurrentAssimpVertexWeight->mVertexId );
					continue;
					}
				const unsigned Slot = NextWeightSlot[CurrentAssimpVertexWeight->mVertexId];
				if ( Slot >= MAX_BONE_WEIGHTS_PER_VERTEX )
					{
					LOG_ERROR ( "Max weight count per vertex exceeded at vertex %u", CurrentAssimpVertexWeight->mVertexId );
					continue;
					}
				Descriptor->BoneWeights[CurrentAssimpVertexWeight->mVertexId * MAX_BONE_WEIGHTS_PER_VERTEX + Slot] = CurrentAssimpVertexWeight->mWeight;
				Descriptor->BoneIndices[CurrentAssimpVertexWeight->mVertexId * MAX_BONE_WEIGHTS_PER_VERTEX + Slot] = BoneIndex;
				NextWeightSlot[CurrentAssimpVertexWeight->mVertexId]++;
				}
			}
		SAFE_DEL_C ( NextWeightSlot );
		}

	Descriptor->AABBox.Min.x = AssimpMesh->mAABB.mMin.x;
	Descriptor->AABBox.Min.y = AssimpMesh->mAABB.mMin.y;
	Descriptor->AABBox.Min.z = AssimpMesh->mAABB.mMin.z;

	Descriptor->AABBox.Max.x = AssimpMesh->mAABB.mMax.x;
	Descriptor->AABBox.Max.y = AssimpMesh->mAABB.mMax.y;
	Descriptor->AABBox.Max.z = AssimpMesh->mAABB.mMax.z;
	LOG_DEBUG ( "Loaded mesh '%s'", Descriptor->MeshName );
	return true;
	}

static bool LoadAssimpAnimation ( const struct aiAnimation *AssimpAnimation, struct AnimationDescriptor *Descriptor )
	{
	memset ( Descriptor, 0, sizeof ( struct AnimationDescriptor ) );

	Descriptor->AnimationName = strdup ( AssimpAnimation->mName.data );
	const double TicksPerSecond = AssimpAnimation->mTicksPerSecond != 0.0 ? AssimpAnimation->mTicksPerSecond : 30.0;
	Descriptor->Duration = AssimpAnimation->mDuration / TicksPerSecond;
	Descriptor->NodeTracks = calloc ( AssimpAnimation->mNumChannels, sizeof ( NodeTrack ) );
	Descriptor->NodeTrackCount = AssimpAnimation->mNumChannels;
	assert ( Descriptor->NodeTracks );
	for ( unsigned ChannelIndex = 0; ChannelIndex < AssimpAnimation->mNumChannels; ++ChannelIndex )
		{
		NodeTrack *CurrentTrack = Descriptor->NodeTracks + ChannelIndex;
		CurrentTrack->NodeName = strdup ( AssimpAnimation->mChannels[ChannelIndex]->mNodeName.data );

		CurrentTrack->Positions = calloc ( AssimpAnimation->mChannels[ChannelIndex]->mNumPositionKeys, sizeof ( NodeTrackKey ) );
		assert ( CurrentTrack->Positions );
		CurrentTrack->PositionCount = AssimpAnimation->mChannels[ChannelIndex]->mNumPositionKeys;
		for ( unsigned KeyIndex = 0; KeyIndex < AssimpAnimation->mChannels[ChannelIndex]->mNumPositionKeys; ++KeyIndex )
			{
			CurrentTrack->Positions[KeyIndex].Time = AssimpAnimation->mChannels[ChannelIndex]->mPositionKeys[KeyIndex].mTime / TicksPerSecond;
			Translate_aiVector3D ( AssimpAnimation->mChannels[ChannelIndex]->mPositionKeys[KeyIndex].mValue, &CurrentTrack->Positions[KeyIndex].Vec3Value );
			}

		CurrentTrack->Rotations = calloc ( AssimpAnimation->mChannels[ChannelIndex]->mNumRotationKeys, sizeof ( NodeTrackKey ) );
		assert ( CurrentTrack->Rotations );
		CurrentTrack->RotationCount = AssimpAnimation->mChannels[ChannelIndex]->mNumRotationKeys;
		for ( unsigned KeyIndex = 0; KeyIndex < AssimpAnimation->mChannels[ChannelIndex]->mNumRotationKeys; ++KeyIndex )
			{
			CurrentTrack->Rotations[KeyIndex].Time = AssimpAnimation->mChannels[ChannelIndex]->mRotationKeys[KeyIndex].mTime / TicksPerSecond;
			Translate_aiQuaternion ( AssimpAnimation->mChannels[ChannelIndex]->mRotationKeys[KeyIndex].mValue, &CurrentTrack->Rotations[KeyIndex].QuatValue );
			}

		CurrentTrack->Scales = calloc ( AssimpAnimation->mChannels[ChannelIndex]->mNumScalingKeys, sizeof ( NodeTrackKey ) );
		assert ( CurrentTrack->Scales );
		CurrentTrack->ScaleCount = AssimpAnimation->mChannels[ChannelIndex]->mNumScalingKeys;
		for ( unsigned KeyIndex = 0; KeyIndex < AssimpAnimation->mChannels[ChannelIndex]->mNumScalingKeys; ++KeyIndex )
			{
			CurrentTrack->Scales[KeyIndex].Time = AssimpAnimation->mChannels[ChannelIndex]->mScalingKeys[KeyIndex].mTime / TicksPerSecond;
			Translate_aiVector3D ( AssimpAnimation->mChannels[ChannelIndex]->mScalingKeys[KeyIndex].mValue, &CurrentTrack->Scales[KeyIndex].Vec3Value );
			}
		}
	LOG_DEBUG ( "Loaded animation '%s'", Descriptor->AnimationName );
	return true;
	}

static void TransformPointByMatrix ( const mat4 World, const vec3 Point, vec3 *Output )
	{
	vec4 Input, Result;
	math_vec4_set ( &Input, Point.x, Point.y, Point.z, 1.0f );
	math_vec4_multiply_by_mat4 ( &Result, World, Input );
	math_vec3_from_vec4 ( Output, Result );
	}

static void TransformDirectionByMatrix ( const mat4 World, const vec3 Direction, vec3 *Output )
	{
	vec4 Input, Result;
	math_vec4_set ( &Input, Direction.x, Direction.y, Direction.z, 0.0f );
	math_vec4_multiply_by_mat4 ( &Result, World, Input );
	math_vec3_from_vec4 ( Output, Result );
	}

// aiCamera position, up, and look-at are relative to the node of the same name.
// mLookAt is a direction. mHorizontalFOV is the half-angle from the view axis to the side of the frame.
// Returns false when the camera cannot be represented, without writing Descriptor.
static bool LoadAssimpCamera ( const struct aiCamera *AssimpCamera, const struct NodeTree *NodeTree, struct CameraDescriptor *Descriptor )
	{
	if ( fabsf ( AssimpCamera->mOrthographicWidth ) > 0.0f )
		{
		LOG_WARNING ( "Skipping orthographic camera '%s'", AssimpCamera->mName.data );
		return false;
		}

	const float Aspect = AssimpCamera->mAspect > 0.0f ? AssimpCamera->mAspect : 1.0f;
	const float HalfHorizontalFOV = AssimpCamera->mHorizontalFOV;
	if ( ( HalfHorizontalFOV <= 0.0f ) || ( HalfHorizontalFOV >= MATH_PI_2 ) )
		{
		LOG_WARNING ( "Skipping camera '%s' with invalid horizontal FOV %f", AssimpCamera->mName.data, HalfHorizontalFOV );
		return false;
		}

	mat4 World;
	const int NodeIndex = NodeTree_FindNodeByName ( NodeTree, AssimpCamera->mName.data );
	if ( NodeIndex < 0 )
		{
		LOG_WARNING ( "Camera '%s' has no matching node; using its local vectors", AssimpCamera->mName.data );
		math_mat4_set_identity_matrix ( &World );
		}
	else
		math_mat4_copy ( &World, NodeTree->NodeWorldMatrices[NodeIndex] );

	vec3 LocalPosition, LocalLook, LocalUp;
	Translate_aiVector3D ( AssimpCamera->mPosition, &LocalPosition );
	Translate_aiVector3D ( AssimpCamera->mLookAt, &LocalLook );
	Translate_aiVector3D ( AssimpCamera->mUp, &LocalUp );

	vec3 WorldPosition, WorldLook, WorldUp;
	TransformPointByMatrix ( World, LocalPosition, &WorldPosition );
	TransformDirectionByMatrix ( World, LocalLook, &WorldLook );
	TransformDirectionByMatrix ( World, LocalUp, &WorldUp );

	if ( math_vec3_normalize ( &WorldLook ) == false )
		{
		vec3 DefaultLook;
		math_vec3_set ( &DefaultLook, 0.0f, 0.0f, 1.0f );
		TransformDirectionByMatrix ( World, DefaultLook, &WorldLook );
		if ( math_vec3_normalize ( &WorldLook ) == false )
			{
			LOG_WARNING ( "Skipping camera '%s' with a degenerate look direction", AssimpCamera->mName.data );
			return false;
			}
		}

	if ( math_vec3_normalize ( &WorldUp ) == false )
		math_vec3_set ( &WorldUp, 0.0f, 1.0f, 0.0f );

	vec3 Side;
	math_vec3_cross_product_to_output ( &Side, WorldLook, WorldUp );
	if ( math_vec3_length_squared ( Side ) < 1.0e-8f )
		{
		if ( fabsf ( WorldLook.y ) < 0.9f )
			math_vec3_set ( &WorldUp, 0.0f, 1.0f, 0.0f );
		else
			math_vec3_set ( &WorldUp, 1.0f, 0.0f, 0.0f );
		}

	float NearPlane = AssimpCamera->mClipPlaneNear;
	float FarPlane = AssimpCamera->mClipPlaneFar;
	if ( NearPlane <= 0.0f )
		NearPlane = 0.1f;
	if ( FarPlane <= NearPlane )
		FarPlane = NearPlane * 10000.0f;

	memset ( Descriptor, 0, sizeof ( struct CameraDescriptor ) );
	Descriptor->CameraName = strdup ( AssimpCamera->mName.data );
	Descriptor->Position = WorldPosition;
	Descriptor->Up = WorldUp;
	Descriptor->Front = WorldLook;
	Descriptor->PerspectiveParameters.FOV = 2.0f * atanf ( tanf ( HalfHorizontalFOV ) / Aspect );
	Descriptor->PerspectiveParameters.Near = NearPlane;
	Descriptor->PerspectiveParameters.Far = FarPlane;
	Descriptor->PerspectiveParameters.AspectRatio = Aspect;
	LOG_DEBUG ( "Loaded camera '%s'", Descriptor->CameraName );
	return true;
	}

static bool Translate_aiLightSourceType ( const enum aiLightSourceType Input, LightType *Output )
	{
	switch ( Input )
		{
		case aiLightSource_POINT:
			*Output = LightType_Point;
			return true;
		case aiLightSource_SPOT:
			*Output = LightType_Spot;
			return true;
		case aiLightSource_DIRECTIONAL:
			*Output = LightType_Directional;
			return true;
		case aiLightSource_AMBIENT:
			*Output = LightType_Ambient;
			return true;
		default:
			return false;
		}
	}

static bool LoadAssimpLight ( const struct aiLight *AssimpLight, const struct NodeTree *NodeTree, struct LightDescriptor *Descriptor )
	{
	LightType Type;
	if ( Translate_aiLightSourceType ( AssimpLight->mType, &Type ) == false )
		{
		LOG_WARNING ( "Skipping unsupported light '%s'", AssimpLight->mName.data );
		return false;
		}

	mat4 World;
	const int NodeIndex = NodeTree_FindNodeByName ( NodeTree, AssimpLight->mName.data );
	if ( NodeIndex < 0 )
		{
		LOG_WARNING ( "Light '%s' has no matching node; using its local vectors", AssimpLight->mName.data );
		math_mat4_set_identity_matrix ( &World );
		}
	else
		math_mat4_copy ( &World, NodeTree->NodeWorldMatrices[NodeIndex] );

	vec3 LocalPosition, LocalDirection;
	Translate_aiVector3D ( AssimpLight->mPosition, &LocalPosition );
	Translate_aiVector3D ( AssimpLight->mDirection, &LocalDirection );

	vec3 WorldPosition, WorldDirection;
	TransformPointByMatrix ( World, LocalPosition, &WorldPosition );
	TransformDirectionByMatrix ( World, LocalDirection, &WorldDirection );

	if ( ( Type == LightType_Directional ) || ( Type == LightType_Spot ) )
		{
		if ( math_vec3_normalize ( &WorldDirection ) == false )
			{
			vec3 DefaultDirection;
			math_vec3_set ( &DefaultDirection, 0.0f, 0.0f, -1.0f );
			TransformDirectionByMatrix ( World, DefaultDirection, &WorldDirection );
			if ( math_vec3_normalize ( &WorldDirection ) == false )
				{
				LOG_WARNING ( "Skipping light '%s' with a degenerate direction", AssimpLight->mName.data );
				return 0;
				}
			}
		}

	memset ( Descriptor, 0, sizeof ( struct LightDescriptor ) );
	Descriptor->LightName = strdup ( AssimpLight->mName.data );
	if ( Descriptor->LightName == NULL )
		return -1;
	Descriptor->Type = Type;
	Descriptor->Position = WorldPosition;
	Descriptor->Direction = WorldDirection;
	Translate_aiColor3D ( AssimpLight->mColorAmbient, &Descriptor->Ambient );
	Translate_aiColor3D ( AssimpLight->mColorDiffuse, &Descriptor->Diffuse );
	Translate_aiColor3D ( AssimpLight->mColorSpecular, &Descriptor->Specular );
	Descriptor->Intensity = 1.0f;
	Descriptor->ConstantAttenuation = AssimpLight->mAttenuationConstant;
	Descriptor->LinearAttenuation = AssimpLight->mAttenuationLinear;
	Descriptor->ExponentialAttenuation = AssimpLight->mAttenuationQuadratic;
	if ( ( Descriptor->ConstantAttenuation == 0.0f ) && ( Descriptor->LinearAttenuation == 0.0f ) && ( Descriptor->ExponentialAttenuation == 0.0f ) )
		Descriptor->ConstantAttenuation = 1.0f;
	Descriptor->InnerCutoffAngle = AssimpLight->mAngleInnerCone;
	Descriptor->OuterCutoffAngle = AssimpLight->mAngleOuterCone;
	LOG_DEBUG ( "Loaded light '%s'", Descriptor->LightName );
	return true;
	}

struct ModelFileLoadOptions GetDefaultModelFileLoadOptions ( void )
	{
	static struct ModelFileLoadOptions DefaultValues =
		{
		.FlipTexturesVertically = true,
		};
	return DefaultValues;
	}

bool LoadFileWithAssimp ( const char *Filename, const struct ModelFileLoadOptions Options, struct DataFileContentDescriptor *FileData )
	{
	unsigned AssimpImportFlags = aiProcess_RemoveRedundantMaterials;
	AssimpImportFlags |= aiProcess_Triangulate;
	AssimpImportFlags |= aiProcess_LimitBoneWeights;// Limit to AI_CONFIG_PP_LBW_MAX_WEIGHTS weights per bone
	AssimpImportFlags |= aiProcess_SortByPType;
	AssimpImportFlags |= aiProcess_GenNormals;
	AssimpImportFlags |= aiProcess_CalcTangentSpace;
	AssimpImportFlags |= aiProcess_ImproveCacheLocality;
	AssimpImportFlags |= aiProcess_FindInstances;// Search for duplicate meshes
	AssimpImportFlags |= aiProcess_GenBoundingBoxes;
	//AssimpImportFlags |= aiProcess_OptimizeMeshes;
	//AssimpImportFlags |= aiProcess_OptimizeGraph;// Remove empty nodes
	//AssimpImportFlags |= aiProcess_ImproveCacheLocality;

	if ( Options.FlipTexturesVertically )
		AssimpImportFlags |= aiProcess_FlipUVs;

	LOG_DEBUG ( "Loading '%s'", Filename );
	const struct aiScene *AssimpScene = aiImportFile ( Filename, AssimpImportFlags );
	if ( !AssimpScene )
		{
		LOG_ERROR ( "Error while loading %s - %s\n", Filename, aiGetErrorString() );
		return false;
		}

	// Loads the node tree, computes world matrices, and loads the mesh-node pairs.
	unsigned NodeCapacity = 0;
	unsigned NodeMeshCount = 0;
	CountAssimpNodes ( AssimpScene->mRootNode, &NodeCapacity, &NodeMeshCount );
	FileData->NodeTree.NodeCount = 0;
	FileData->NodeTree.Nodes = calloc ( NodeCapacity, sizeof ( struct TreeNode ) );
	if ( FileData->NodeTree.Nodes == NULL )
		goto OnError;
	if ( NodeMeshCount != 0 )
		{
		FileData->MeshNodePairs = calloc ( NodeMeshCount, sizeof ( struct MeshNodePair ) );
		if ( FileData->MeshNodePairs == NULL )
			goto OnError;
		}
	FileData->MeshNodePairCount = 0;
	LoadAssimpNode ( &FileData->NodeTree, -1, AssimpScene->mRootNode, FileData->MeshNodePairs, &FileData->MeshNodePairCount );
	NodeTree_ComputeWorldMatrices ( &FileData->NodeTree );

	// Loads any embedded textures
	if ( AssimpScene->mNumTextures != 0 )
		{
		LOG_DEBUG ( "Loading %u textures", AssimpScene->mNumTextures );
		FileData->TextureCount = 0;
		FileData->Textures = calloc ( AssimpScene->mNumTextures, sizeof ( crTextureDescriptor ) );
		if ( FileData->Textures == NULL )
			goto OnError;

		for ( unsigned TextureIndex = 0; TextureIndex < AssimpScene->mNumTextures; ++TextureIndex )
			{
			crTextureDescriptor NewDescriptor;
			if ( LoadAssimpTexture ( AssimpScene->mTextures[TextureIndex], &NewDescriptor ) == false )
				goto OnError;
			FileData->Textures[TextureIndex] = NewDescriptor;
			++FileData->TextureCount;
			}
		}

	// Loads all materials, and checks for embedded textures in the materials
	if ( AssimpScene->mNumMaterials != 0 )
		{
		LOG_DEBUG ( "Loading %u materials", AssimpScene->mNumMaterials );
		FileData->MaterialCount = 0;
		FileData->Materials = calloc ( AssimpScene->mNumMaterials, sizeof ( struct MaterialDescriptor ) );
		if ( FileData->Materials == NULL )
			goto OnError;
		for ( unsigned MaterialIndex = 0; MaterialIndex < AssimpScene->mNumMaterials; ++MaterialIndex )
			{
			struct MaterialDescriptor NewDescriptor;
			if ( LoadAssimpMaterial ( AssimpScene->mMaterials[MaterialIndex], &NewDescriptor ) == false )
				goto OnError;

			// Check for embedded textures
			for ( unsigned TextureTypeIterator = 0; TextureTypeIterator < ( unsigned ) MatTexType_Count; ++TextureTypeIterator )
				{
				if ( NewDescriptor.Textures[TextureTypeIterator].TextureName == NULL )
					continue;
				if ( ( strlen ( NewDescriptor.Textures[TextureTypeIterator].TextureName ) >= 2 ) && ( NewDescriptor.Textures[TextureTypeIterator].TextureName[0] == '*' ) ) // If it mentions an embedded texture...
					{
					int TextureIndex = atoi ( NewDescriptor.Textures[TextureTypeIterator].TextureName + 1 );
					free ( NewDescriptor.Textures[TextureTypeIterator].TextureName );
					NewDescriptor.Textures[TextureTypeIterator].TextureName = NULL;
					if ( ( TextureIndex >= 0 ) && ( ( unsigned ) TextureIndex < FileData->TextureCount ) && ( FileData->Textures[TextureIndex].TextureName != NULL ) )
						NewDescriptor.Textures[TextureTypeIterator].TextureName = strdup ( FileData->Textures[TextureIndex].TextureName );
					}
				}
			FileData->Materials[MaterialIndex] = NewDescriptor;
			++FileData->MaterialCount;
			}
		}

	// Loads all meshes, matching the bones to nodes
	if ( AssimpScene->mNumMeshes != 0 )
		{
		LOG_DEBUG ( "Loading %u meshes", AssimpScene->mNumMeshes );
		FileData->MeshCount = 0;
		FileData->Meshes = calloc ( AssimpScene->mNumMeshes, sizeof ( struct MeshDescriptor ) );
		if ( FileData->Meshes == NULL )
			goto OnError;

		for ( unsigned MeshIndex = 0; MeshIndex < AssimpScene->mNumMeshes; ++MeshIndex )
			{
			if ( LoadAssimpMesh ( AssimpScene->mMeshes[MeshIndex], &FileData->Meshes[MeshIndex] ) == false )
				goto OnError;

			// Match mesh Bones to nodes
			for ( unsigned BoneIndex = 0; BoneIndex < FileData->Meshes[MeshIndex].BoneCount; ++BoneIndex )
				{
				int NodeIndex = NodeTree_FindNodeByName ( &FileData->NodeTree, FileData->Meshes[MeshIndex].Bones[BoneIndex].BoneName );
				if ( NodeIndex != -1 )
					FileData->Meshes[MeshIndex].Bones[BoneIndex].NodeIndex = NodeIndex;
				else
					LOG_ERROR ( "Unable to find matching node for bone '%s'", FileData->Meshes[MeshIndex].Bones[BoneIndex].BoneName );
				}
			const unsigned MaterialIndex = AssimpScene->mMeshes[MeshIndex]->mMaterialIndex;
			if ( ( MaterialIndex < FileData->MaterialCount ) && ( FileData->Materials[MaterialIndex].MaterialName != NULL ) )
				FileData->Meshes[MeshIndex].MaterialName = strdup ( FileData->Materials[MaterialIndex].MaterialName );
			else
				FileData->Meshes[MeshIndex].MaterialName = NULL;
			++FileData->MeshCount;
			}
		}

	// Loads all animations
	if ( AssimpScene->mNumAnimations != 0 )
		{
		LOG_DEBUG ( "Loading %u animations", AssimpScene->mNumAnimations );
		FileData->AnimationCount = 0;
		FileData->Animations = calloc ( AssimpScene->mNumAnimations, sizeof ( struct AnimationDescriptor ) );
		if ( FileData->Animations == NULL )
			goto OnError;

		for ( unsigned AnimationIndex = 0; AnimationIndex < AssimpScene->mNumAnimations; ++AnimationIndex )
			{
			if ( LoadAssimpAnimation ( AssimpScene->mAnimations[AnimationIndex], &FileData->Animations[AnimationIndex] ) == false )
				goto OnError;
			++FileData->AnimationCount;
			}
		}

	// Loads all cameras
	if ( AssimpScene->mNumCameras != 0 )
		{
		LOG_DEBUG ( "Loading %u cameras", AssimpScene->mNumCameras );
		FileData->CameraCount = 0;
		FileData->Cameras = calloc ( AssimpScene->mNumCameras, sizeof ( struct CameraDescriptor ) );
		if ( FileData->Cameras == NULL )
			goto OnError;

		for ( unsigned CameraIndex = 0; CameraIndex < AssimpScene->mNumCameras; ++CameraIndex )
			{
			if ( LoadAssimpCamera ( AssimpScene->mCameras[CameraIndex], &FileData->NodeTree, &FileData->Cameras[CameraIndex] ) == false )
				goto OnError;
			++FileData->CameraCount;
			}
		}

	if ( AssimpScene->mNumLights != 0 )
		{
		LOG_DEBUG ( "Loading %u lights", AssimpScene->mNumLights );
		FileData->LightCount = 0;
		FileData->Lights = calloc ( AssimpScene->mNumLights, sizeof ( struct LightDescriptor ) );
		if ( FileData->Lights == NULL )
			goto OnError;

		for ( unsigned LightIndex = 0; LightIndex < AssimpScene->mNumLights; ++LightIndex )
			{
			if ( LoadAssimpLight ( AssimpScene->mLights[LightIndex], &FileData->NodeTree, &FileData->Lights[LightIndex] ) == false )
				goto OnError;
			++FileData->LightCount;
			}
		}

	LOG_DEBUG ( "Finished loading '%s'", Filename );
	aiReleaseImport ( AssimpScene );
	return true;

OnError:
	LOG_ERROR ( "Error while loading '%s'", Filename );
	DestroyDataFileContentDescriptor ( FileData );
	if ( AssimpScene != NULL )
		aiReleaseImport ( AssimpScene );
	return false;
	}

static char *FullSupportedExtensionBlock = NULL;
static PointerArray SupportedModelFileExtension = {0};

static bool GatherSupportedFileExtensions ( void )
	{
	// First, count how many extensions there are.
	struct aiString SupportedAssimpExtensions = { 0 };
	aiGetExtensionList ( &SupportedAssimpExtensions );
	if ( SupportedAssimpExtensions.length == 0 )
		return false;

	unsigned SupportedModelFileExtensionCount = 1;
	char *Pointer = strchr ( SupportedAssimpExtensions.data, ';' );
	while ( Pointer != NULL )
		{
		++SupportedModelFileExtensionCount;
		Pointer = strchr ( Pointer + 1, ';' );
		}

	// Second, reserve space in our array for all of those Pointers
	PointerArray_Clear ( &SupportedModelFileExtension );
	ASSERT_FAIL ( PointerArray_EnsureFreeSpace ( &SupportedModelFileExtension, SupportedModelFileExtensionCount ) == true );
	SAFE_DEL_C ( FullSupportedExtensionBlock );

	// Third, instead of a gazillion tiny allocations, make one big one for all the strings.
	FullSupportedExtensionBlock = calloc ( SupportedAssimpExtensions.length + 1, sizeof ( char ) );
	ASSERT_FAIL ( FullSupportedExtensionBlock );
	memcpy ( FullSupportedExtensionBlock, SupportedAssimpExtensions.data, SupportedAssimpExtensions.length );

	// Fourth, add all the Pointers to the array, substituting ; for NULL
	Pointer = FullSupportedExtensionBlock;
	while ( Pointer != NULL )
		{
		PointerArray_AddAtEnd ( &SupportedModelFileExtension, Pointer );
		Pointer = strchr ( Pointer + 1, ';' );
		if ( Pointer == NULL )
			break;
		*Pointer = 0;
		++Pointer;
		}
	return true;
	}

bool IsValidModelFile ( const char *Filename )
	{
	// If I haven't created the supported file extension list, do it now
	if ( FullSupportedExtensionBlock == NULL )
		{
		if ( GatherSupportedFileExtensions() == false )
			return false;
		}

	const char *Extension = strrchr ( Filename, '.' );
	if ( Extension == NULL )
		return false;

	for ( unsigned Index = 0; Index < SupportedModelFileExtension.Count; ++Index )
		{
#if defined (PLATFORM_COMPILER_MSVC)
		if ( PathMatchSpecA ( Filename, ( const char * ) SupportedModelFileExtension.Data[Index] ) )
			return true;
#else
		if ( fnmatch ( ( const char * ) SupportedModelFileExtension.Data[Index], Filename, FNM_CASEFOLD ) == 0 )
			return true;
#endif
		}
	return false;
	}

const PointerArray GetSupportedModelFileExtensions ( void )
	{
	// If I haven't created the supported file extension list, do it now
	if ( FullSupportedExtensionBlock == NULL )
		GatherSupportedFileExtensions();
	return SupportedModelFileExtension;
	}
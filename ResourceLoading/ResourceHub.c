#include "ResourceHub.h"
#include <Platform/Logger.h>
#include <Platform/PointerList.h>
#include <string.h>

#define TotalResourceTypes 6

typedef struct ResourceEntry
	{
	union
		{
		struct
			{
			crTextureHandle TextureHandle;
			crTextureDescriptor Descriptor;
			} TextureResource;
		struct
			{
			struct MaterialData Data;
			struct MaterialDescriptor Descriptor;
			} MaterialResource;
		struct
			{
			struct MeshData Data;
			struct MeshDescriptor Descriptor;
			} MeshResource;
		struct
			{
			struct ModelData Data;
			struct ModelDescriptor Descriptor;
			} ModelResource;
		struct
			{
			crShaderHandle ShaderHandle;
			scShaderDefinition ShaderDefinition;
			crShaderCode ShaderCode;
			bool UseCreator;
			} ShaderResource;
		struct
			{
			struct AnimationDescriptor Descriptor;
			} AnimationResource;
		};
	ResourceHub_Type Type;
	char *Name;
	bool Built;
	} ResourceEntry;

static PointerList EntriesByType[TotalResourceTypes];

static ResourceEntry *GetResourceEntryFromHandle ( const ResourceHandle Handle )
	{
	if ( Handle == NULL )
		return NULL;
	PointerListNode *Node = ( PointerListNode * ) Handle;
	ResourceEntry *EntryData = ( ResourceEntry * ) PointerList_GetNodeData ( Node );
	return EntryData;
	}

static const char *Stringify_ResourceHub_Type ( const ResourceHub_Type Value )
	{
	switch ( Value )
		{
#define STRINGIFY(X) case ResourceType_##X: return #X;
			STRINGIFY ( Texture );
			STRINGIFY ( Material );
			STRINGIFY ( Mesh );
			STRINGIFY ( Model );
			STRINGIFY ( Shader );
			STRINGIFY ( Animation );
#undef STRINGIFY
		}
	return "Unhandled enum value";
	}

ResourceHandle ResourceHub_CreateEntry ( const ResourceHub_Type Type, const char *Name )
	{
	if ( Name == NULL )
		return ResourceHandle_Invalid;

	ResourceHandle ExistingEntry = ResourceHub_FindResource ( Type, Name );
	if ( ExistingEntry != ResourceHandle_Invalid )
		{
		LOG_WARNING ( "Resource '%s' of type '%s' already exists!", Name, Stringify_ResourceHub_Type ( Type ) );
		return ResourceHandle_Invalid;
		}
	ResourceEntry *NewEntry = calloc ( 1, sizeof ( ResourceEntry ) );
	if ( !NewEntry )
		return NULL;
	NewEntry->Type = Type;
	NewEntry->Name = strdup ( Name );
	LOG_DEBUG ( "Added resource '%s' type '%s'", Name, Stringify_ResourceHub_Type ( Type ) );
	PointerListNode *Node = PointerList_AddAtEnd ( &EntriesByType[Type], NewEntry );
	return Node;
	}

bool ResourceHub_DestroyEntry ( const ResourceHandle EntryHandle )
	{
	PointerListNode *Node = ( PointerListNode * ) EntryHandle;
	ResourceEntry *EntryData = ( ResourceEntry * ) PointerList_GetNodeData ( Node );

	switch ( EntryData->Type )
		{
		case ResourceType_Texture:
			{
			crDestroyTextureDescriptor ( &EntryData->TextureResource.Descriptor );
			if ( EntryData->TextureResource.TextureHandle != crTextureHandle_Invalid )
				crDeleteTexture ( EntryData->TextureResource.TextureHandle );
			break;
			}
		case ResourceType_Material:
			{
			DestroyMaterialDescriptor ( &EntryData->MaterialResource.Descriptor );
			break;
			}
		case ResourceType_Mesh:
			{
			DestroyMeshDescriptor ( &EntryData->MeshResource.Descriptor );
			//if ( EntryData->Built == true )// Maybe I can remove this, so that a failed resource build actually destroys the leftovers
				DestroyMeshData ( &EntryData->MeshResource.Data );
			break;
			}
		case ResourceType_Model:
			{
			DestroyModelDescriptor ( &EntryData->ModelResource.Descriptor );
			//if ( EntryData->Built == true )// Maybe I can remove this, so that a failed resource build actually destroys the leftovers
				DestroyModelData ( &EntryData->ModelResource.Data );
			break;
			}
		case ResourceType_Shader:
			{
			SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.FragmentShader );
			SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.VertexShader );
			SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.GeometryShader );
			if ( EntryData->ShaderResource.ShaderHandle != crShaderHandle_Invalid )
				crDeleteShader ( EntryData->ShaderResource.ShaderHandle );
			break;
			}
		case ResourceType_Animation:
			{
			DestroyAnimationDescriptor ( &EntryData->AnimationResource.Descriptor );
			break;
			}
		}

	PointerList_DestroyNode ( &EntriesByType[EntryData->Type], Node );
	SAFE_DEL_C ( EntryData->Name );
	free ( EntryData );
	return true;
	}

void ResourceHub_DestroyAll ( void )
	{
	for ( unsigned Type = 0; Type < TotalResourceTypes; ++Type )
		{
		while ( PointerList_GetSize ( &EntriesByType[Type] ) > 0 )
			{
			PointerListNode *NodeIterator = PointerList_GetFirst ( &EntriesByType[Type] );
			ResourceHub_DestroyEntry ( NodeIterator );
			}
		}
	}

bool ResourceHub_SetTextureDescriptor ( const ResourceHandle EntryHandle, const crTextureDescriptor *Descriptor )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Texture ) )
		return false;
	crDestroyTextureDescriptor ( &EntryData->TextureResource.Descriptor );
	crCopyTextureDescriptor ( &EntryData->TextureResource.Descriptor, Descriptor );
	EntryData->Built = false;
	return true;
	}

crTextureDescriptor *ResourceHub_GetTextureDescriptor ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Texture ) )
		return NULL;
	return &EntryData->TextureResource.Descriptor;
	}

crTextureHandle ResourceHub_GetTextureHandle ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Texture ) )
		return NULL;
	if ( ResourceHub_BuildResource ( EntryHandle ) == false )
		return NULL;
	return EntryData->TextureResource.TextureHandle;
	}

bool ResourceHub_SetMaterialDescriptor ( const ResourceHandle EntryHandle, const struct MaterialDescriptor *Descriptor )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Material ) )
		return false;
	DestroyMaterialDescriptor ( &EntryData->MaterialResource.Descriptor );
	CopyMaterialDescriptor ( &EntryData->MaterialResource.Descriptor, Descriptor );
	EntryData->Built = false;
	return true;
	}

struct MaterialDescriptor *ResourceHub_GetMaterialDescriptor ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Material ) )
		return NULL;
	return &EntryData->MaterialResource.Descriptor;
	}

struct MaterialData *ResourceHub_GetMaterialData ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Material ) )
		return NULL;
	if ( ResourceHub_BuildResource ( EntryHandle ) == false )
		return NULL;
	return &EntryData->MaterialResource.Data;
	}

bool ResourceHub_SetMeshDescriptor ( const ResourceHandle EntryHandle, const struct MeshDescriptor *Descriptor )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Mesh ) )
		return false;
	DestroyMeshDescriptor ( &EntryData->MeshResource.Descriptor );
	CopyMeshDescriptor ( &EntryData->MeshResource.Descriptor, Descriptor );
	EntryData->Built = false;
	return true;
	}

struct MeshDescriptor *ResourceHub_GetMeshDescriptor ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Mesh ) )
		return NULL;
	return &EntryData->MeshResource.Descriptor;
	}

struct MeshData *ResourceHub_GetMeshData ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Mesh ) )
		return NULL;
	if ( ResourceHub_BuildResource ( EntryHandle ) == false )
		return NULL;
	return &EntryData->MeshResource.Data;
	}

bool ResourceHub_SetModelDescriptor ( const ResourceHandle EntryHandle, const struct ModelDescriptor *Descriptor )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Model ) )
		return false;
	DestroyModelDescriptor ( &EntryData->ModelResource.Descriptor );
	CopyModelDescriptor ( &EntryData->ModelResource.Descriptor, Descriptor );
	EntryData->Built = false;
	return true;
	}

struct ModelDescriptor *ResourceHub_GetModelDescriptor ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Model ) )
		return NULL;
	return &EntryData->ModelResource.Descriptor;
	}

struct ModelData *ResourceHub_GetModelData ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Model ) )
		return NULL;
	if ( ResourceHub_BuildResource ( EntryHandle ) == false )
		return NULL;
	return &EntryData->ModelResource.Data;
	}

bool ResourceHub_SetShaderDefinition ( const ResourceHandle EntryHandle, const scShaderDefinition *Definition )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Shader ) )
		return false;
	SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.VertexShader );
	SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.FragmentShader );
	SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.GeometryShader );
	EntryData->ShaderResource.ShaderDefinition = *Definition;
	EntryData->ShaderResource.UseCreator = true;
	EntryData->Built = false;
	return true;
	}

bool ResourceHub_SetShaderCode ( const ResourceHandle EntryHandle, const crShaderCode Code )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Shader ) )
		return false;
	SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.VertexShader );
	SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.FragmentShader );
	SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.GeometryShader );
	EntryData->ShaderResource.ShaderCode.FragmentShader = ( Code.FragmentShader ? strdup ( Code.FragmentShader ) : NULL );
	EntryData->ShaderResource.ShaderCode.GeometryShader = ( Code.GeometryShader ? strdup ( Code.GeometryShader ) : NULL );
	EntryData->ShaderResource.ShaderCode.VertexShader = ( Code.VertexShader ? strdup ( Code.VertexShader ) : NULL );

	EntryData->ShaderResource.UseCreator = false;
	EntryData->Built = false;
	return true;
	}

crShaderCode *ResourceHub_GetShaderCode ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Shader ) )
		return NULL;
	return &EntryData->ShaderResource.ShaderCode;
	}

crShaderHandle ResourceHub_GetShaderHandle ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Shader ) )
		return NULL;
	if ( ResourceHub_BuildResource ( EntryHandle ) == false )
		return NULL;
	return EntryData->ShaderResource.ShaderHandle;
	}

bool ResourceHub_SetAnimationDescriptor ( const ResourceHandle EntryHandle, const struct AnimationDescriptor *Descriptor )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Animation ) )
		return false;
	DestroyAnimationDescriptor ( &EntryData->AnimationResource.Descriptor );
	CopyAnimationDescriptor ( &EntryData->AnimationResource.Descriptor, Descriptor );
	EntryData->Built = false;
	return true;
	}

struct AnimationDescriptor *ResourceHub_GetAnimationDescriptor ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( ( EntryData == NULL ) || ( EntryData->Type != ResourceType_Animation ) )
		return NULL;
	return &EntryData->AnimationResource.Descriptor;
	}

ResourceHandle ResourceHub_FindResource ( const ResourceHub_Type Type, const char *Name )
	{
	if ( Name == NULL )
		return ResourceHandle_Invalid;

	PointerListNode *Node = PointerList_GetFirst ( &EntriesByType[Type] );
	while ( Node != NULL )
		{
		ResourceEntry *EntryData = ( ResourceEntry * ) PointerList_GetNodeData ( Node );
		if ( ( EntryData->Type == Type ) && ( strcmp ( Name, EntryData->Name ) == 0 ) )
			return Node;
		Node = PointerList_GetNextNode ( Node );
		}
	return NULL;
	}

bool ResourceHub_BuildResource ( const ResourceHandle EntryHandle )
	{
	ResourceEntry *EntryData = GetResourceEntryFromHandle ( EntryHandle );
	if ( EntryData == NULL )
		return false;

	if ( EntryData->Built == true )
		return true;
	switch ( EntryData->Type )
		{
		case ResourceType_Texture:
			{
			if ( EntryData->TextureResource.TextureHandle != crTextureHandle_Invalid )
				{
				crDeleteTexture ( EntryData->TextureResource.TextureHandle );
				EntryData->TextureResource.TextureHandle = crTextureHandle_Invalid;
				}
			LOG_DEBUG ( "Loading texture '%s'", EntryData->Name );
			EntryData->TextureResource.TextureHandle = crCreateTexture ( EntryData->TextureResource.Descriptor );
			EntryData->Built = ( EntryData->TextureResource.TextureHandle != crTextureHandle_Invalid );
			LOG_DEBUG ( "Loaded texture with handle %p", EntryData->TextureResource.TextureHandle );
			break;
			}
		case ResourceType_Material:
			{
			LOG_DEBUG ( "Building material '%s'", EntryData->Name );

			// Set all textures for this material
			for ( unsigned TextureIndex = 0; TextureIndex < MatTexType_Count; ++TextureIndex )
				{
				if ( EntryData->MaterialResource.Descriptor.Textures[TextureIndex].TextureName == NULL )
					{
					EntryData->MaterialResource.Data.Textures[TextureIndex].Handle = crTextureHandle_Invalid;
					continue;
					}
				ResourceHandle HubTextureHandle = ResourceHub_FindResource ( ResourceType_Texture, EntryData->MaterialResource.Descriptor.Textures[TextureIndex].TextureName );
				if ( HubTextureHandle == NULL )
					{
					LOG_ERROR ( "Unable to find texture '%s' in resource hub", EntryData->MaterialResource.Descriptor.Textures[TextureIndex].TextureName );
					return false;
					}

				if ( ResourceHub_BuildResource ( HubTextureHandle ) == false )
					return false;

				EntryData->MaterialResource.Data.Textures[TextureIndex].Handle = ResourceHub_GetTextureHandle ( HubTextureHandle );
				EntryData->MaterialResource.Data.Textures[TextureIndex].FilterSettings = EntryData->MaterialResource.Descriptor.Textures[TextureIndex].FilterSettings;
				EntryData->MaterialResource.Data.Textures[TextureIndex].WrapSettings = EntryData->MaterialResource.Descriptor.Textures[TextureIndex].WrapSettings;
				}
			math_vec3_copy ( &EntryData->MaterialResource.Data.Diffuse, EntryData->MaterialResource.Descriptor.Diffuse );
			math_vec3_copy ( &EntryData->MaterialResource.Data.Emissive, EntryData->MaterialResource.Descriptor.Emissive );
			math_vec3_copy ( &EntryData->MaterialResource.Data.Specular, EntryData->MaterialResource.Descriptor.Specular );
			EntryData->MaterialResource.Data.Shininess = EntryData->MaterialResource.Descriptor.Shininess;
			EntryData->Built = true;
			break;
			}
		case ResourceType_Mesh:
			{
			LOG_DEBUG ( "Building mesh '%s'", EntryData->Name );
			DestroyMeshData ( &EntryData->MeshResource.Data );
			if ( BuildMeshDataFromDescriptor ( EntryData->MeshResource.Descriptor, &EntryData->MeshResource.Data ) == false )
				return false;
			if ( EntryData->MeshResource.Descriptor.MaterialName != NULL )
				{
				ResourceHandle MaterialResourceHandle = ResourceHub_FindResource ( ResourceType_Material, EntryData->MeshResource.Descriptor.MaterialName );
				if ( MaterialResourceHandle == NULL )
					{
					LOG_ERROR ( "Unable to find material '%s' in resource hub", EntryData->MeshResource.Descriptor.MaterialName );
					return false;
					}
				if ( ResourceHub_BuildResource ( MaterialResourceHandle ) == false )
					return false;
				EntryData->MeshResource.Data.Material = *ResourceHub_GetMaterialData ( MaterialResourceHandle );
				}
			EntryData->Built = true;
			break;
			}
		case ResourceType_Model:
			{
			LOG_DEBUG ( "Building model '%s'", EntryData->Name );
			DestroyModelData ( &EntryData->ModelResource.Data );
			for ( unsigned Index = 0; Index < EntryData->ModelResource.Descriptor.MeshCount; ++Index )
				{
				ResourceHandle ResourceHandle = ResourceHub_FindResource ( ResourceType_Mesh, EntryData->ModelResource.Descriptor.Meshes[Index].MeshName );
				if ( ResourceHandle == NULL )
					{
					LOG_ERROR ( "Missing mesh '%s'", EntryData->ModelResource.Descriptor.Meshes[Index].MeshName );
					return false;
					}
				if ( ResourceHub_BuildResource ( ResourceHandle ) == false )
					{
					LOG_ERROR ( "Unable to build mesh '%s'", EntryData->ModelResource.Descriptor.Meshes[Index].MeshName );
					return false;
					}
				}

			EntryData->ModelResource.Data.Meshes = calloc ( EntryData->ModelResource.Descriptor.MeshCount, sizeof ( struct MeshData ) );
			if ( EntryData->ModelResource.Data.Meshes == NULL )
				return false;
			for ( unsigned Index = 0; Index < EntryData->ModelResource.Descriptor.MeshCount; ++Index )
				{
				ResourceHandle ResourceHandle = ResourceHub_FindResource ( ResourceType_Mesh, EntryData->ModelResource.Descriptor.Meshes[Index].MeshName );
				EntryData->ModelResource.Data.Meshes[Index] = *ResourceHub_GetMeshData ( ResourceHandle );
				}
			EntryData->ModelResource.Data.MeshCount = EntryData->ModelResource.Descriptor.MeshCount;

			NodeTree_Copy ( &EntryData->ModelResource.Data.NodeTree, &EntryData->ModelResource.Descriptor.NodeTree );
			EntryData->ModelResource.Data.MeshNodePairCount = EntryData->ModelResource.Descriptor.MeshNodePairCount;
			if ( EntryData->ModelResource.Descriptor.MeshNodePairCount != 0 )
				{
				EntryData->ModelResource.Data.MeshNodePairs = malloc ( EntryData->ModelResource.Descriptor.MeshNodePairCount * sizeof ( struct MeshNodePair ) );
				if ( EntryData->ModelResource.Data.MeshNodePairs == NULL )
					return false;
				memcpy ( EntryData->ModelResource.Data.MeshNodePairs, EntryData->ModelResource.Descriptor.MeshNodePairs, EntryData->ModelResource.Descriptor.MeshNodePairCount * sizeof ( struct MeshNodePair ) );
				}

			EntryData->ModelResource.Data.AABBox = EntryData->ModelResource.Descriptor.AABBox;
			EntryData->Built = true;
			break;
			}
		case ResourceType_Shader:
			{
			LOG_DEBUG ( "Building shader '%s'", EntryData->Name );
			SAFE_DELETE_SHADER ( EntryData->ShaderResource.ShaderHandle );
			if ( EntryData->ShaderResource.UseCreator )
				{
				SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.VertexShader );
				SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.FragmentShader );
				SAFE_DEL_C ( EntryData->ShaderResource.ShaderCode.GeometryShader );
				EntryData->ShaderResource.ShaderHandle = scAssembleShader ( EntryData->ShaderResource.ShaderDefinition );
				}
			else
				{
				EntryData->ShaderResource.ShaderHandle = crCreateShader ( EntryData->ShaderResource.ShaderCode );
				}
			EntryData->Built = ( EntryData->ShaderResource.ShaderHandle != crShaderHandle_Invalid );
			return ( EntryData->ShaderResource.ShaderHandle != crShaderHandle_Invalid );
			}
		default:
			{
			LOG_ERROR ( "Unhandled resource type" );
			return false;
			}
		}
	return EntryData->Built;
	}

unsigned ResourceHub_GetResourceCountByType ( const ResourceHub_Type Type )
	{
	return EntriesByType[Type].Count;
	}

ResourceHandle ResourceHub_GetResourceByTypeAndIndex ( const ResourceHub_Type Type, const unsigned Index )
	{
	if ( Index >= EntriesByType[Type].Count )
		return NULL;
	PointerListNode *NodeIterator = PointerList_GetFirst ( &EntriesByType[Type] );
	for ( unsigned IteratorIndex = 0; IteratorIndex < Index; ++IteratorIndex )
		{
		NodeIterator = PointerList_GetNextNode ( NodeIterator );
		}
	return ( ResourceHandle ) NodeIterator;
	}

#include "ModelDescriptor.h"
#include <string.h>
#include <Platform/Logger.h>

void LogModelDescriptor ( const struct ModelDescriptor Descriptor, const int Indentation )
	{
	LOG_DEBUG ( "%*sModel '%s' - Mesh count %u", Indentation, "", Descriptor.Name, Descriptor.MeshCount );
	for ( unsigned Index = 0; Index < Descriptor.MeshCount; ++Index )
		{
		LogMeshDescriptor ( Descriptor.Meshes[Index], Indentation + 1 );
		}
	}

void CopyModelDescriptor ( struct ModelDescriptor *Output, const struct ModelDescriptor *Input )
	{
	Output->Name = Input->Name ? strdup ( Input->Name ) : NULL;
	Output->MeshCount = Input->MeshCount;
	if ( Input->MeshCount )
		{
		Output->Meshes = calloc ( Output->MeshCount, sizeof ( struct MeshDescriptor ) );
		ASSERT_FAIL ( Output->Meshes != NULL );
		for ( unsigned MeshIndex = 0; MeshIndex < Input->MeshCount; ++MeshIndex )
			{
			CopyMeshDescriptor ( Output->Meshes + MeshIndex, Input->Meshes + MeshIndex );
			}
		}

	NodeTree_Copy ( &Output->NodeTree, &Input->NodeTree );
	Output->MeshNodePairCount = Input->MeshNodePairCount;
	if ( Input->MeshNodePairCount != 0 )
		{
		Output->MeshNodePairs = malloc ( Input->MeshNodePairCount * sizeof ( struct MeshNodePair ) );
		ASSERT_FAIL ( Output->MeshNodePairs != NULL );
		memcpy ( Output->MeshNodePairs, Input->MeshNodePairs, Input->MeshNodePairCount * sizeof ( struct MeshNodePair ) );
		}
	memcpy ( &Output->AABBox, &Input->AABBox, sizeof ( struct AABB ) );
	}

void DestroyModelDescriptor ( struct ModelDescriptor *Descriptor )
	{
	SAFE_DEL_C ( Descriptor->Name );
	for ( unsigned MeshIndex = 0; MeshIndex < Descriptor->MeshCount; ++MeshIndex )
		{
		DestroyMeshDescriptor ( Descriptor->Meshes + MeshIndex );
		}
	SAFE_DEL_C ( Descriptor->Meshes );
	Descriptor->MeshCount = 0;

	NodeTree_Destroy ( &Descriptor->NodeTree );
	SAFE_DEL_C ( Descriptor->MeshNodePairs );
	Descriptor->MeshNodePairCount = 0;
	AABB_InitEmpty ( &Descriptor->AABBox );
	}

void CalculateModelDescriptorAABB ( struct ModelDescriptor *Descriptor )
	{
	AABB_InitEmpty ( &Descriptor->AABBox );
	if ( Descriptor->NodeTree.NodeCount == 0 )
		return;

	if ( Descriptor->NodeTree.NodeWorldMatrices == NULL )
		NodeTree_ComputeWorldMatrices ( &Descriptor->NodeTree );
	for ( unsigned PairIndex = 0; PairIndex < Descriptor->MeshNodePairCount; ++PairIndex )
		{
		const unsigned MeshIndex = Descriptor->MeshNodePairs[PairIndex].MeshIndex;
		const unsigned NodeIndex = Descriptor->MeshNodePairs[PairIndex].NodeIndex;
		if ( ( MeshIndex >= Descriptor->MeshCount ) || ( NodeIndex >= Descriptor->NodeTree.NodeCount ) )
			continue;
		struct AABB TransformedBox;
		AABB_Transform ( &TransformedBox, &Descriptor->Meshes[MeshIndex].AABBox, &Descriptor->NodeTree.NodeWorldMatrices[NodeIndex] );
		AABB_Join ( &Descriptor->AABBox, &Descriptor->AABBox, &TransformedBox );
		}
	}
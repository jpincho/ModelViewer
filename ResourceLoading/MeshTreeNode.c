#include "MeshTreeNode.h"
#include <stdlib.h>
#include <string.h>

int FindMeshTreeNodeByName ( const struct MeshTreeNode *NodeTree, const unsigned NodeCount, const char *Name )
	{
	if ( Name == NULL )
		return -1;

	for ( unsigned Index = 0; Index < NodeCount; ++Index )
		{
		if ( ( NodeTree[Index].NodeName != NULL ) && ( strcmp ( NodeTree[Index].NodeName, Name ) == 0 ) )
			return ( int ) Index;
		}
	return -1;
	}

void GetMeshTreeNodeWorldMatrix ( const struct MeshTreeNode *NodeTree, const int NodeIndex, mat4 *World )
	{
	if ( NodeIndex < 0 )
		{
		math_mat4_set_identity_matrix ( World );
		return;
		}

	const int Parent = NodeTree[NodeIndex].ParentNode;
	if ( Parent < 0 )
		{
		math_mat4_copy ( World, NodeTree[NodeIndex].DefaultTransformationMatrix );
		return;
		}

	mat4 ParentWorld;
	GetMeshTreeNodeWorldMatrix ( NodeTree, Parent, &ParentWorld );
	math_mat4_multiply ( World, ParentWorld, NodeTree[NodeIndex].DefaultTransformationMatrix );
	}
	
void ComputeMeshTreeNodeWorldMatrices ( const struct MeshTreeNode *NodeTree, const unsigned NodeCount, mat4 *WorldMatrices )
	{
	for ( unsigned Index = 0; Index < NodeCount; ++Index )
		{
		const int Parent = NodeTree[Index].ParentNode;
		if ( Parent < 0 )
			math_mat4_copy ( &WorldMatrices[Index], NodeTree[Index].DefaultTransformationMatrix );
		else if ( ( unsigned ) Parent < Index )
			math_mat4_multiply ( &WorldMatrices[Index], WorldMatrices[Parent], NodeTree[Index].DefaultTransformationMatrix );
		else
			{
			mat4 Accumulated;
			math_mat4_copy ( &Accumulated, NodeTree[Index].DefaultTransformationMatrix );
			int Walk = Parent;
			while ( Walk >= 0 )
				{
				mat4 Combined;
				math_mat4_multiply ( &Combined, NodeTree[Walk].DefaultTransformationMatrix, Accumulated );
				math_mat4_copy ( &Accumulated, Combined );
				Walk = NodeTree[Walk].ParentNode;
				}
			math_mat4_copy ( &WorldMatrices[Index], Accumulated );
			}
		}
	}

void CopyMeshTreeNode ( struct MeshTreeNode *Output, const struct MeshTreeNode *Input )
	{
	memcpy ( Output, Input, sizeof ( struct MeshTreeNode ) );
	Output->NodeName = Input->NodeName ? strdup ( Input->NodeName ) : NULL;
	if ( Input->ChildNodeCount != 0 )
		{
		Output->ChildNodes = malloc ( sizeof ( int ) * Input->ChildNodeCount );
		ASSERT_FAIL ( Output->ChildNodes != NULL );
		memcpy ( Output->ChildNodes, Input->ChildNodes, sizeof ( int ) * Input->ChildNodeCount );
		}
	if ( Input->MeshIndexCount )
		{
		Output->MeshIndices = malloc ( sizeof ( uint32_t ) * Input->MeshIndexCount );
		ASSERT_FAIL ( Output->MeshIndices != NULL );
		memcpy ( Output->MeshIndices, Input->MeshIndices, sizeof ( uint32_t ) * Input->MeshIndexCount );
		}
	}

void DestroyMeshTreeNode ( struct MeshTreeNode *node )
	{
	SAFE_DEL_C ( node->ChildNodes );
	SAFE_DEL_C ( node->MeshIndices );
	SAFE_DEL_C ( node->NodeName );
	}

void LogMeshTreeNode ( struct MeshTreeNode *NodeTree, const unsigned NodeIndex, const unsigned Depth )
	{
	for ( unsigned index = 0; index < Depth; ++index )
		printf ( "  " );
	printf ( "Node '%s' (parent %d) with %u meshes and %u children\n", NodeTree[NodeIndex].NodeName, NodeTree[NodeIndex].ParentNode, NodeTree[NodeIndex].MeshIndexCount, NodeTree[NodeIndex].ChildNodeCount );
	for ( unsigned child_index = 0; child_index < NodeTree[NodeIndex].ChildNodeCount; ++child_index )
		{
		LogMeshTreeNode ( NodeTree, NodeTree[NodeIndex].ChildNodes[child_index], Depth + 1 );
		}
	}
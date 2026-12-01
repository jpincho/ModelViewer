#include "NodeTree.h"
#include <stdlib.h>
#include <string.h>
#include <Platform/Logger.h>

void NodeTree_CopyTreeNode ( struct TreeNode *Output, const struct TreeNode *Input )
	{
	memcpy ( Output, Input, sizeof ( struct TreeNode ) );
	Output->NodeName = Input->NodeName ? strdup ( Input->NodeName ) : NULL;
	if ( Input->ChildNodeCount != 0 )
		{
		Output->ChildNodes = malloc ( sizeof ( int ) * Input->ChildNodeCount );
		ASSERT_FAIL ( Output->ChildNodes != NULL );
		memcpy ( Output->ChildNodes, Input->ChildNodes, sizeof ( int ) * Input->ChildNodeCount );
		}
	}

void NodeTree_Copy ( struct NodeTree *Output, const struct NodeTree *Input )
	{
	SAFE_DEL_C ( Output->Nodes );
	Output->NodeCount = Input->NodeCount;
	Output->Nodes = malloc ( sizeof ( struct TreeNode ) * Input->NodeCount );
	ASSERT_FAIL ( Output->Nodes != NULL );
	for ( unsigned Index = 0; Index < Input->NodeCount; ++Index )
		{
		NodeTree_CopyTreeNode ( &Output->Nodes[Index], &Input->Nodes[Index] );
		}
	NodeTree_ComputeWorldMatrices ( Output );
	}

void NodeTree_Destroy ( struct NodeTree *NodeTree )
	{
	if ( NodeTree == NULL )
		return;
	for ( unsigned Index = 0; Index < NodeTree->NodeCount; ++Index )
		{
		SAFE_DEL_C ( NodeTree->Nodes[Index].NodeName );
		SAFE_DEL_C ( NodeTree->Nodes[Index].ChildNodes );
		}
	SAFE_DEL_C ( NodeTree->Nodes );
	SAFE_DEL_C ( NodeTree->NodeWorldMatrices );
	NodeTree->NodeCount = 0;
	}

static void LogTreeNode ( struct TreeNode *NodeTree, const int NodeIndex, const int Indentation )
	{
	LOG_DEBUG ( "%*sNode '%s' (parent %d) with %u children\n", Indentation, "", NodeTree[NodeIndex].NodeName, NodeTree[NodeIndex].ParentNode, NodeTree[NodeIndex].ChildNodeCount );
	for ( unsigned ChildIndex = 0; ChildIndex < NodeTree[NodeIndex].ChildNodeCount; ++ChildIndex )
		{
		LogTreeNode ( NodeTree, NodeTree[NodeIndex].ChildNodes[ChildIndex], Indentation + 1 );
		}
	}

void NodeTree_Log ( const struct NodeTree *NodeTree )
	{
	LogTreeNode ( NodeTree->Nodes, 0, 0 );
	}

int NodeTree_FindNodeByName ( const struct NodeTree *NodeTree, const char *Name )
	{
	if ( Name == NULL )
		return -1;

	for ( unsigned Index = 0; Index < NodeTree->NodeCount; ++Index )
		{
		if ( ( NodeTree->Nodes[Index].NodeName != NULL ) && ( strcmp ( NodeTree->Nodes[Index].NodeName, Name ) == 0 ) )
			return ( int ) Index;
		}
	return -1;
	}

void NodeTree_ComputeWorldMatrices ( struct NodeTree *NodeTree )
	{
	SAFE_DEL_C ( NodeTree->NodeWorldMatrices );
	NodeTree->NodeWorldMatrices = malloc ( sizeof ( mat4 ) * NodeTree->NodeCount );
	ASSERT_FAIL ( NodeTree->NodeWorldMatrices != NULL );
	for ( unsigned Index = 0; Index < NodeTree->NodeCount; ++Index )
		{
		const int Parent = NodeTree->Nodes[Index].ParentNode;
		if ( Parent < 0 )
			math_mat4_copy ( &NodeTree->NodeWorldMatrices[Index], NodeTree->Nodes[Index].DefaultTransformationMatrix );
		else if ( ( unsigned ) Parent < Index )
			math_mat4_multiply ( &NodeTree->NodeWorldMatrices[Index], NodeTree->NodeWorldMatrices[Parent], NodeTree->Nodes[Index].DefaultTransformationMatrix );
		else
			{
			mat4 Accumulated;
			math_mat4_copy ( &Accumulated, NodeTree->Nodes[Index].DefaultTransformationMatrix );
			int Walk = Parent;
			while ( Walk >= 0 )
				{
				mat4 Combined;
				math_mat4_multiply ( &Combined, NodeTree->Nodes[Walk].DefaultTransformationMatrix, Accumulated );
				math_mat4_copy ( &Accumulated, Combined );
				Walk = NodeTree->Nodes[Walk].ParentNode;
				}
			math_mat4_copy ( &NodeTree->NodeWorldMatrices[Index], Accumulated );
			}
		}
	}

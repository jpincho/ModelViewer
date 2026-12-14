#pragma once
#include <Math/mathlib.h>
#include <Platform/Platform.h>

BEGIN_C_DECLARATIONS
struct TreeNode
	{
	char *NodeName;
	mat4 DefaultTransformationMatrix;
	vec3 DefaultTranslation;
	quat DefaultOrientation;
	vec3 DefaultScale;
	int *ChildNodes;
	unsigned ChildNodeCount;
	int ParentNode;
	};

struct NodeTree
	{
	struct TreeNode *Nodes;
	unsigned NodeCount;
	mat4 *NodeWorldMatrices;
	};

void NodeTree_CopyTreeNode ( struct TreeNode *Output, const struct TreeNode *Input );
void NodeTree_Copy ( struct NodeTree *Output, const struct NodeTree *Input );
void NodeTree_Destroy ( struct NodeTree *NodeTree );
void NodeTree_Log ( const struct NodeTree *NodeTree );

int NodeTree_FindNodeByName ( const struct NodeTree *NodeTree, const char *Name );
void NodeTree_ComputeWorldMatrices ( struct NodeTree *NodeTree );

struct MeshNodePair
	{
	unsigned NodeIndex;
	unsigned MeshIndex;
	};
END_C_DECLARATIONS
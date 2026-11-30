#pragma once
#include <Math/mathlib.h>
#include <stdint.h>
#include <Platform/Platform.h>

BEGIN_C_DECLARATIONS
struct MeshTreeNode
	{
	char *NodeName;
	mat4 DefaultTransformationMatrix;
	uint32_t *MeshIndices;
	unsigned MeshIndexCount;
	int *ChildNodes;
	unsigned ChildNodeCount;
	int ParentNode;
	};

int FindMeshTreeNodeByName ( const struct MeshTreeNode *NodeTree, const unsigned NodeCount, const char *Name );
void GetMeshTreeNodeWorldMatrix ( const struct MeshTreeNode *NodeTree, const int NodeIndex, mat4 *World );
void ComputeMeshTreeNodeWorldMatrices ( const struct MeshTreeNode *NodeTree, const unsigned NodeCount, mat4 *WorldMatrices );
void CopyMeshTreeNode ( struct MeshTreeNode *Output, const struct MeshTreeNode *Input );
void DestroyMeshTreeNode ( struct MeshTreeNode *Node );
void LogMeshTreeNode ( struct MeshTreeNode *NodeTree, const unsigned NodeIndex, const unsigned Depth );
END_C_DECLARATIONS
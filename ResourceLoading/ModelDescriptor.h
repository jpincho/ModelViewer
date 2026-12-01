#pragma once
#include "MeshDescriptor.h"
#include "NodeTree.h"
#include "AABB.h"

#define MAX_WEIGHTS_PER_VERTEX 4

struct ModelDescriptor
	{
	char *Name;
	struct MeshDescriptor *Meshes;
	unsigned MeshCount;
	struct NodeTree NodeTree;

	struct MeshNodePair *MeshNodePairs;
	unsigned MeshNodePairCount;

	struct AABB AABBox;
	};

void LogModelDescriptor ( const struct ModelDescriptor Descriptor, const int Indentation );
void CopyModelDescriptor ( struct ModelDescriptor *Output, const struct ModelDescriptor *Input );
void DestroyModelDescriptor ( struct ModelDescriptor *Descriptor );
void CalculateModelDescriptorAABB ( struct ModelDescriptor *Descriptor );
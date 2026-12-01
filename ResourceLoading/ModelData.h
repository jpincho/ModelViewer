#pragma once
#include "ModelDescriptor.h"
#include "MeshData.h"

struct ModelData
	{
	struct NodeTree NodeTree;

	struct MeshNodePair *MeshNodePairs;
	unsigned MeshNodePairCount;

	struct MeshData *Meshes;
	unsigned MeshCount;

	struct AABB AABBox;
	};

void DestroyModelData ( struct ModelData *Data );
#pragma once
#include <Platform/Platform.h>
#include "ModelDescriptor.h"
#include "MeshDescriptor.h"
#include "MaterialDescriptor.h"
#include "AnimationDescriptor.h"
#include "CameraDescriptor.h"
#include "LightDescriptor.h"
#include <C_CrossRenderer/Texture.h>

struct DataFileContentDescriptor
	{
	char *Filename;
	struct MeshDescriptor *Meshes;
	unsigned MeshCount;
	struct MaterialDescriptor *Materials;
	unsigned MaterialCount;
	crTextureDescriptor *Textures;
	unsigned TextureCount;
	struct AnimationDescriptor *Animations;
	unsigned AnimationCount;
	struct CameraDescriptor *Cameras;
	unsigned CameraCount;
	struct NodeTree NodeTree;
	struct MeshNodePair *MeshNodePairs;
	unsigned MeshNodePairCount;
	struct LightDescriptor *Lights;
	unsigned LightCount;
	};

BEGIN_C_DECLARATIONS
void DestroyDataFileContentDescriptor ( struct DataFileContentDescriptor *Descriptor );
END_C_DECLARATIONS

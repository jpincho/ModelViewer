#include "ModelData.h"
#include <Platform/Platform.h>

void DestroyModelData ( struct ModelData *Data )
	{
	SAFE_DEL_C ( Data->Meshes );
	Data->MeshCount = 0;
	
	NodeTree_Destroy ( &Data->NodeTree );
	SAFE_DEL_C ( Data->MeshNodePairs );
	Data->MeshNodePairCount = 0;
	}

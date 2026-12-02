#include "DataFileContentDescriptor.h"

void DestroyDataFileContentDescriptor ( struct DataFileContentDescriptor *Descriptor )
	{
	SAFE_DEL_C ( Descriptor->Filename );
	
	for ( unsigned index = 0; index < Descriptor->MeshCount; ++index )
		{
		DestroyMeshDescriptor ( &Descriptor->Meshes[index] );
		}
	Descriptor->MeshCount = 0;
	SAFE_DEL_C ( Descriptor->Meshes );

	for ( unsigned index = 0; index < Descriptor->MaterialCount; ++index )
		{
		DestroyMaterialDescriptor ( &Descriptor->Materials[index] );
		}
	Descriptor->MaterialCount = 0;
	SAFE_DEL_C ( Descriptor->Materials );

	for ( unsigned index = 0; index < Descriptor->TextureCount; ++index )
		{
		crDestroyTextureDescriptor ( &Descriptor->Textures[index] );
		}
	Descriptor->TextureCount = 0;
	SAFE_DEL_C ( Descriptor->Textures );

	NodeTree_Destroy ( &Descriptor->NodeTree );
	SAFE_DEL_C ( Descriptor->MeshNodePairs );
	Descriptor->MeshNodePairCount = 0;

	for ( unsigned index = 0; index < Descriptor->AnimationCount; ++index )
		{
		DestroyAnimationDescriptor ( &Descriptor->Animations[index] );
		}
	Descriptor->AnimationCount = 0;
	SAFE_DEL_C ( Descriptor->Animations );

	for ( unsigned index = 0; index < Descriptor->CameraCount; ++index )
		{
		DestroyCameraDescriptor ( &Descriptor->Cameras[index] );
		}
	Descriptor->CameraCount = 0;
	SAFE_DEL_C ( Descriptor->Cameras );

	for ( unsigned index = 0; index < Descriptor->LightCount; ++index )
		{
		DestroyLightDescriptor ( &Descriptor->Lights[index] );
		}
	Descriptor->LightCount = 0;
	SAFE_DEL_C ( Descriptor->Lights );
	}
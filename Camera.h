#pragma once
#include <Platform/Platform.h>
#include "ResourceLoading/CameraDescriptor.h"
#include "BaseTransform.h"

BEGIN_C_DECLARATIONS
struct CameraData
	{
	struct
		{
		float FOV, AspectRatio, Near, Far;
		} PerspectiveParameters;
	struct BaseTransform Transform;

	struct
		{
		mat4 ProjectionMatrix, ViewMatrix, ViewProjectionMatrix;
		bool DirtyPerspective;
		} CachedValues;
	};

bool BuildCameraDataFromDescriptor ( const struct CameraDescriptor Descriptor, struct CameraData *Data );
void SetCameraPosition ( struct CameraData *Camera, const vec3 NewPosition );
void SetCameraOrientation ( struct CameraData *Camera, const quat NewOrientation );
void SetCameraPerspectiveParameters ( struct CameraData *Camera, const float NewFOV, const float NewAspectRatio, const float NewNear, const float NewFar );
void SetCameraPerspectiveAspectRatio ( struct CameraData *Camera, const float NewAspectRatio );
void UpdateCameraMatrices ( struct CameraData *CameraData );

END_C_DECLARATIONS

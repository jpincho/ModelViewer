#pragma once
#include <Platform/Platform.h>
#include <Math/mathlib.h>

BEGIN_C_DECLARATIONS
struct CameraDescriptor
	{
	char *CameraName;
	vec3 Position;
	vec3 Up;
	vec3 Front; // View direction, not a look-at point.
	struct
		{
		float FOV, AspectRatio, Near, Far;
		} PerspectiveParameters;
	};

void LogCameraDescriptor ( const struct CameraDescriptor *Descriptor, const int Indentation );
void DestroyCameraDescriptor ( struct CameraDescriptor *Camera );
void CopyCameraDescriptor ( struct CameraDescriptor *Output, const struct CameraDescriptor *Input );
END_C_DECLARATIONS

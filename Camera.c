#include "Camera.h"

bool BuildCameraDataFromDescriptor ( const struct CameraDescriptor Descriptor, struct CameraData *Data )
	{
	vec3 LookAtPoint;
	math_vec3_add ( &LookAtPoint, Descriptor.Position, Descriptor.Front );

	mat4 ViewMatrix;
	math_mat4_set_view_matrix ( &ViewMatrix, Descriptor.Position, LookAtPoint, Descriptor.Up );
	mat4 InverseViewMatrix;
	math_mat4_inverse ( &InverseViewMatrix, ViewMatrix );
	math_mat4_to_quat ( &Data->Transform.Orientation, InverseViewMatrix );
	Data->Transform.Position = Descriptor.Position;
	SetCameraPerspectiveParameters ( Data, Descriptor.PerspectiveParameters.FOV, Descriptor.PerspectiveParameters.AspectRatio, Descriptor.PerspectiveParameters.Near, Descriptor.PerspectiveParameters.Far );
	Data->Transform.CachedValues.Dirty = true;
	return true;
	}

void SetCameraPosition ( struct CameraData *Camera, const vec3 NewPosition )
	{
	Camera->Transform.Position = NewPosition;
	Camera->Transform.CachedValues.Dirty = true;
	}

void SetCameraOrientation ( struct CameraData *Camera, const quat NewOrientation )
	{
	Camera->Transform.Orientation = NewOrientation;
	Camera->Transform.CachedValues.Dirty = true;
	}

void SetCameraPerspectiveParameters ( struct CameraData *Camera, const float NewFOV, const float NewAspectRatio, const float NewNear, const float NewFar )
	{
	Camera->PerspectiveParameters.AspectRatio = NewAspectRatio;
	Camera->PerspectiveParameters.Far = NewFar;
	Camera->PerspectiveParameters.Near = NewNear;
	Camera->PerspectiveParameters.FOV = NewFOV;
	Camera->CachedValues.DirtyPerspective = true;
	}

void SetCameraPerspectiveAspectRatio ( struct CameraData *Camera, const float NewAspectRatio )
	{
	Camera->PerspectiveParameters.AspectRatio = NewAspectRatio;
	Camera->CachedValues.DirtyPerspective = true;
	}

void UpdateCameraMatrices ( struct CameraData *Camera )
	{
	if ( Camera->CachedValues.DirtyPerspective == true )
		{
		math_mat4_set_perspective_matrix ( &Camera->CachedValues.ProjectionMatrix, Camera->PerspectiveParameters.FOV, Camera->PerspectiveParameters.AspectRatio, Camera->PerspectiveParameters.Near, Camera->PerspectiveParameters.Far );
		math_mat4_multiply ( &Camera->CachedValues.ViewProjectionMatrix, Camera->CachedValues.ProjectionMatrix, Camera->CachedValues.ViewMatrix );
		Camera->CachedValues.DirtyPerspective = false;
		}
	if ( Camera->Transform.CachedValues.Dirty == true )
		{
		// Update transform
		BaseTransform_UpdateCachedValues ( &Camera->Transform );

		vec3 NegZAxis;
		math_vec3_scale ( &NegZAxis, Camera->Transform.CachedValues.ZAxis, -1.0f );
		math_vec3_add ( &NegZAxis, NegZAxis, Camera->Transform.Position );
		math_mat4_set_right_handed_view_matrix ( &Camera->CachedValues.ViewMatrix, Camera->Transform.Position, NegZAxis, Camera->Transform.CachedValues.YAxis );
		math_mat4_multiply ( &Camera->CachedValues.ViewProjectionMatrix, Camera->CachedValues.ProjectionMatrix, Camera->CachedValues.ViewMatrix );
		}
	}

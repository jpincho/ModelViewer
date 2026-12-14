#pragma once
#include <Platform/Platform.h>
#include <Math/mathlib.h>

BEGIN_C_DECLARATIONS
struct BaseTransform
	{
	vec3 Position;
	quat Orientation;
	struct
		{
		mat4 TransformMatrix;
		vec3 XAxis, YAxis, ZAxis;
		bool Dirty;
		} CachedValues;
	};

void BaseTransform_UpdateCachedValues ( struct BaseTransform *Transform );
void BaseTransform_SetOrientationFromAxisAngle ( struct BaseTransform *Transform, const vec3 NewAxis, const float NewAngle );
void BaseTransform_SetOrientationFromEulerAngles ( struct BaseTransform *Transform, const vec3 Angles );
void BaseTransform_RotateAroundAxisAngle ( struct BaseTransform *Transform, const vec3 NewAxis, const float NewAngle );
void BaseTransform_Rotate ( struct BaseTransform *Transform, const quat Rotation );
void BaseTransform_GetTransformationMatrix ( struct BaseTransform *Transform, mat4 *Output );
void BaseTransform_GetDirectionVectors ( struct BaseTransform *Transform, vec3 *XAxis, vec3 *YAxis, vec3 *ZAxis );
END_C_DECLARATIONS

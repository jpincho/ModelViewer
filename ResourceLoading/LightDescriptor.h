#pragma once
#include <Math/mathlib.h>
#include <Platform/Platform.h>

BEGIN_C_DECLARATIONS
typedef enum
	{
	LightType_Point,
	LightType_Spot,
	LightType_Directional,
	LightType_Ambient
	} LightType;

struct LightDescriptor
	{
	LightType Type;
	char *LightName;
	vec3 Position;
	vec3 Direction;
	vec3 Ambient, Diffuse, Specular;
	float Intensity;
	float ConstantAttenuation;
	float LinearAttenuation;
	float ExponentialAttenuation;
	float InnerCutoffAngle, OuterCutoffAngle;
	};

struct AmbientLightDescriptor
	{
	vec3 Color;
	float Intensity;
	};

void LogLightDescriptor ( const struct LightDescriptor *Descriptor, const int Indentation );
void DestroyLightDescriptor ( struct LightDescriptor *Light );
void CopyLightDescriptor ( struct LightDescriptor *Output, const struct LightDescriptor *Input );
const char *Stringify_LightType ( const LightType Value );
END_C_DECLARATIONS

#include "LightDescriptor.h"
#include <Platform/Logger.h>
#include <string.h>
#include <stdlib.h>

void LogLightDescriptor ( const struct LightDescriptor *Descriptor, const int Indentation )
	{
	LOG_DEBUG ( "%*sLight '%s'", Indentation, "", Descriptor->LightName );
	LOG_DEBUG ( "%*sType %s", Indentation + 1, "", Stringify_LightType ( Descriptor->Type ) );
	LOG_DEBUG ( "%*sPosition %.02f %.02f %.02f", Indentation + 1, "", Descriptor->Position.x, Descriptor->Position.y, Descriptor->Position.z );
	LOG_DEBUG ( "%*sDirection %.02f %.02f %.02f", Indentation + 1, "", Descriptor->Direction.x, Descriptor->Direction.y, Descriptor->Direction.z );
	LOG_DEBUG ( "%*sAmbient %.02f %.02f %.02f", Indentation + 1, "", Descriptor->Ambient.x, Descriptor->Ambient.y, Descriptor->Ambient.z );
	LOG_DEBUG ( "%*sDiffuse %.02f %.02f %.02f", Indentation + 1, "", Descriptor->Diffuse.x, Descriptor->Diffuse.y, Descriptor->Diffuse.z );
	LOG_DEBUG ( "%*sSpecular %.02f %.02f %.02f", Indentation + 1, "", Descriptor->Specular.x, Descriptor->Specular.y, Descriptor->Specular.z );
	LOG_DEBUG ( "%*sIntensity %.02f", Indentation + 1, "", Descriptor->Intensity );
	LOG_DEBUG ( "%*sConstantAttenuation %.02f", Indentation + 1, "", Descriptor->ConstantAttenuation );
	LOG_DEBUG ( "%*sLinearAttenuation %.02f", Indentation + 1, "", Descriptor->LinearAttenuation );
	LOG_DEBUG ( "%*sExponentialAttenuation %.02f", Indentation + 1, "", Descriptor->ExponentialAttenuation );
	LOG_DEBUG ( "%*sInnerCutoffAngle %.02f", Indentation + 1, "", Descriptor->InnerCutoffAngle );
	LOG_DEBUG ( "%*sOuterCutoffAngle %.02f", Indentation + 1, "", Descriptor->OuterCutoffAngle );
	}

void DestroyLightDescriptor ( struct LightDescriptor *Light )
	{
	SAFE_DEL_C ( Light->LightName );
	memset ( Light, 0, sizeof ( struct LightDescriptor ) );
	}

void CopyLightDescriptor ( struct LightDescriptor *Output, const struct LightDescriptor *Input )
	{
	memcpy ( Output, Input, sizeof ( struct LightDescriptor ) );
	Output->LightName = Input->LightName ? strdup ( Input->LightName ) : NULL;
	}

const char *Stringify_LightType ( const LightType Value )
	{
	switch ( Value )
		{
#define STRINGIFY(X) case LightType_##X: return #X;
			STRINGIFY ( Point );
			STRINGIFY ( Spot );
			STRINGIFY ( Directional );
			STRINGIFY ( Ambient );
#undef STRINGIFY
		}
	return "unknown";
	}

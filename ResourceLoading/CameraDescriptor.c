#include "CameraDescriptor.h"
#include <Platform/Logger.h>
#include <string.h>
#include <stdlib.h>

void LogCameraDescriptor ( const struct CameraDescriptor *Descriptor, const int Indentation )
	{
	LOG_DEBUG ( "%*sCamera '%s'", Indentation, "", Descriptor->CameraName );
	LOG_DEBUG ( "%*sPosition %.02f %.02f %.02f", Indentation + 1, "", Descriptor->Position.x, Descriptor->Position.y, Descriptor->Position.z );
	LOG_DEBUG ( "%*sFront %.02f %.02f %.02f", Indentation + 1, "", Descriptor->Front.x, Descriptor->Front.y, Descriptor->Front.z );
	LOG_DEBUG ( "%*sUp %.02f %.02f %.02f", Indentation + 1, "", Descriptor->Up.x, Descriptor->Up.y, Descriptor->Up.z );
	}

void DestroyCameraDescriptor ( struct CameraDescriptor *Camera )
	{
	SAFE_DEL_C ( Camera->CameraName );
	memset ( Camera, 0, sizeof ( struct CameraDescriptor ) );
	}

void CopyCameraDescriptor ( struct CameraDescriptor *Output, const struct CameraDescriptor *Input )
	{
	memcpy ( Output, Input, sizeof ( struct CameraDescriptor ) );
	Output->CameraName = Input->CameraName ? strdup ( Input->CameraName ) : NULL;
	}

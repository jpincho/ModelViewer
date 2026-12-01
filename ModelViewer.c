#include <Platform/Platform.h>
#include <Platform/PlatformTime.h>
#include <Platform/Logger.h>
#include <Platform/ArrayUtils.h>
#include <C_CrossRenderer/CrossRenderer.h>
#include <CrossUI/CrossUI.h>
#include "ResourceLoading/ResourceHub.h"
#include "ResourceLoading/DataFileContentDescriptor.h"
#include "Camera.h"
#include "EventDispatcher.h"
#include "CameraInput.h"
#include "Utils.h"
#include "ModelRenderData.h"
#include "SkeletonRenderData.h"

static struct
	{
	crFramebufferHandle MainWindowFramebuffer;
	bool ShouldQuit;
	bool ForceRenderCommandUpdate;
	ivec2 LastMousePosition;
	bool HaveLastMousePosition;
	ResourceHandle CurrentAnimationHandle;
	struct ModelRenderData ModelRenderData;
	struct SkeletonRenderData SkeletonRenderData;
	struct BaseTransform BaseTransform;
	struct CameraDescriptor *Cameras;
	size_t CameraCount, CameraCapacity;
	unsigned CurrentCameraIndex;
	struct CameraData MainCamera;
	struct
		{
		bool AutoFit;
		bool Wireframe, ShowSkeleton;
		} Options;
	} ModelViewerData = {0};

//#define TEST_FILENAME MODEL_PATH "/GLTF/Character1/untitled.gltf"
//#define TEST_FILENAME MODEL_PATH "/GLTF/buster_drone/busterDrone.gltf"
//#define TEST_FILENAME "/home/jpincho/Programming/External/Intel Models/main_sponza/NewSponza_Main_glTF_003.gltf"
#define TEST_FILENAME "/home/jpincho/Programming/External/Cathedral/TutorialCathedral.fbx"

static bool LoadScene ( const char *Filename );
static void AutoFit ( void );

static void ResetCurrentCamera ( void )
	{
	if ( ModelViewerData.CameraCount == 0 )
		return;

	BuildCameraDataFromDescriptor ( ModelViewerData.Cameras[ModelViewerData.CurrentCameraIndex], &ModelViewerData.MainCamera );
	ModelViewerData.MainCamera.Transform.CachedValues.Dirty = true;
	if ( ( ModelViewerData.CurrentCameraIndex == ModelViewerData.CameraCount - 1 ) && ( ModelViewerData.Options.AutoFit ) )
		AutoFit();
	else
		UpdateModelRenderDataWithTransform ( &ModelViewerData.ModelRenderData, &ModelViewerData.BaseTransform, 1.0f );
	}

static bool ClientAreaAspectRatio ( float *AspectRatio )
	{
	uvec2 ClientAreaDimensions;
	crGetWindowClientAreaDimensions ( crGetMainWindowHandle(), &ClientAreaDimensions );
	if ( ( ClientAreaDimensions.x == 0 ) || ( ClientAreaDimensions.y == 0 ) )
		return false;
	*AspectRatio = ( float ) ClientAreaDimensions.x / ( float ) ClientAreaDimensions.y;
	return true;
	}

static void AddDefaultCamera ( void )
	{
	struct CameraDescriptor NewCameraDescriptor = {0};
	NewCameraDescriptor.Up.y = 1.0f;
	NewCameraDescriptor.Position.y = 2.5f;
	NewCameraDescriptor.Position.z = 5.0f;
	NewCameraDescriptor.Front.z = -1.0f;
	float AspectRatio = 0.0f;
	if ( ClientAreaAspectRatio ( &AspectRatio ) )
		NewCameraDescriptor.PerspectiveParameters.AspectRatio = AspectRatio;
	NewCameraDescriptor.PerspectiveParameters.Near = 0.1f;
	NewCameraDescriptor.PerspectiveParameters.Far = 1000.0f;
	NewCameraDescriptor.PerspectiveParameters.FOV = MATH_PI_2;
	NewCameraDescriptor.CameraName = strdup ( "Default camera" );

	if ( Array_EnsureFreeSpace ( ( void * * ) &ModelViewerData.Cameras, ModelViewerData.CameraCount, &ModelViewerData.CameraCapacity, sizeof ( struct CameraDescriptor ), 1, false ) == false )
		{
		free ( NewCameraDescriptor.CameraName );
		return;
		}
	ModelViewerData.Cameras[ModelViewerData.CameraCount++] = NewCameraDescriptor;
	}

static void SetCurrentCameraIndex ( const unsigned Index )
	{
	if ( Index >= ModelViewerData.CameraCount )
		return;

	ModelViewerData.CurrentCameraIndex = Index;
	LOG_DEBUG ( "Camera set to index %u ('%s')", ModelViewerData.CurrentCameraIndex, ModelViewerData.Cameras[ModelViewerData.CurrentCameraIndex].CameraName != NULL ? ModelViewerData.Cameras[ModelViewerData.CurrentCameraIndex].CameraName : "" );
	ResetCurrentCamera();
	}

static void ToggleWireframe ( void )
	{
	ModelViewerData.Options.Wireframe = !ModelViewerData.Options.Wireframe;
	for ( unsigned Index = 0; Index < ModelViewerData.ModelRenderData.MeshRenderDataCount; ++Index )
		{
		crRenderCommand *Command = &ModelViewerData.ModelRenderData.MeshRenderData[Index].Command;
		if ( ModelViewerData.Options.Wireframe )
			Command->State.PolygonMode.State = crPolygonMode_Line;
		else
			Command->State.PolygonMode.State = crPolygonMode_Fill;
		}
	LOG_DEBUG ( "Wireframe: %d", ModelViewerData.Options.Wireframe );
	}

static void ToggleSkeleton ( void )
	{
	ModelViewerData.Options.ShowSkeleton = !ModelViewerData.Options.ShowSkeleton;
	LOG_DEBUG ( "ShowSkeleton: %d", ModelViewerData.Options.ShowSkeleton );
	}

static void ToggleAutoFit ( void )
	{
	ModelViewerData.Options.AutoFit = !ModelViewerData.Options.AutoFit;
	LOG_DEBUG ( "AutoFit: %d", ModelViewerData.Options.AutoFit );
	if ( ModelViewerData.CurrentCameraIndex == ModelViewerData.CameraCount - 1 )
		{
		ResetCurrentCamera();
		}
	}

static void AutoFit ( void )
	{
	float Scale = 1.0f;
	AdjustToFit ( ModelViewerData.ModelRenderData.OriginalModelData->AABBox, &ModelViewerData.MainCamera, &Scale );
	UpdateModelRenderDataWithTransform ( &ModelViewerData.ModelRenderData, &ModelViewerData.BaseTransform, Scale );
	LOG_DEBUG ( "While autofitting, scale set to %.02f, camera moved to %f %f %f", Scale, ModelViewerData.MainCamera.Transform.Position.x, ModelViewerData.MainCamera.Transform.Position.y, ModelViewerData.MainCamera.Transform.Position.z );
	}

static void KeyStateChanged_Callback ( const crWindowHandle Handle, const crKeyCode KeyCode, const bool State )
	{
	static bool LeftCtrlPressed = false, RightCtrlPressed = false;
	static bool OPressed = false, F1Pressed = false, F2Pressed = false, F3Pressed = false;

	edSendKeyStateChangedEvent ( Handle, KeyCode, State );
	switch ( KeyCode )
		{
		case crKeyCode_Escape:
			{
			ModelViewerData.ShouldQuit = true;
			break;
			}
		case crKeyCode_F1:
			{
			if ( ( State == true ) && ( F1Pressed == false ) )
				ToggleWireframe();
			F1Pressed = State;
			break;
			}
		case crKeyCode_F2:
			{
			if ( ( State == true ) && ( F2Pressed == false ) )
				ToggleSkeleton();
			F2Pressed = State;
			break;
			}
		case crKeyCode_F3:
			{
			if ( ( State == true ) && ( F3Pressed == false ) && ( ModelViewerData.CameraCount != 0 ) )
				SetCurrentCameraIndex ( ( ModelViewerData.CurrentCameraIndex + 1 ) % ModelViewerData.CameraCount );
			F3Pressed = State;
			break;
			}
		case crKeyCode_F4:
			{
			if ( ( State == true ) && ( ModelViewerData.CameraCount != 0 ) )
				ToggleAutoFit();
			break;
			}
		case crKeyCode_LeftControl:
			{
			LeftCtrlPressed = State;
			break;
			}
		case crKeyCode_RightControl:
			{
			RightCtrlPressed = State;
			break;
			}
		case crKeyCode_LeftAlt:
		case crKeyCode_RightAlt:
			{
			CameraInput_SetMouseViewEnabled ( State );
			break;
			}
		case crKeyCode_O:
			{
			if ( ( ( LeftCtrlPressed ) || ( RightCtrlPressed ) ) && ( State == true ) && ( OPressed == false ) )
				{
				char *SelectedFilename = NULL;
				SelectedFilename = cuiOpenFileDialog ( NULL, "Load model file", "All|*;|All valid|*.gltf;*.glb;|GLTF|*.gltf;|GLTF Binary|*.glb" );
				if ( SelectedFilename == NULL )
					{
					LOG_ERROR ( "Error selecting file" );
					free ( SelectedFilename );
					break;
					}

				if ( LoadScene ( SelectedFilename ) == false )
					LOG_ERROR ( "Unable to load model" );
				free ( SelectedFilename );
				}
			OPressed = State;
			break;
			}
		case crKeyCode_R:
			{
			ResetCurrentCamera();
			break;
			}
		}
	}

static void WindowClosed_Callback ( const crWindowHandle Handle )
	{
	ModelViewerData.ShouldQuit = true;
	}

static void MouseMoved_Callback ( const crWindowHandle Handle, const ivec2 NewPosition )
	{
	ivec2 Delta = { 0, 0 };
	if ( ModelViewerData.HaveLastMousePosition )
		{
		Delta.x = NewPosition.x - ModelViewerData.LastMousePosition.x;
		Delta.y = NewPosition.y - ModelViewerData.LastMousePosition.y;
		}
	ModelViewerData.LastMousePosition = NewPosition;
	ModelViewerData.HaveLastMousePosition = true;
	edSendMouseMovedEvent ( Handle, NewPosition, Delta );
	}

static void WindowResized_Callback ( const crWindowHandle Handle, const uvec2 NewSize )
	{
	if ( ModelViewerData.MainWindowFramebuffer != NULL )
		{
		crDeleteFramebuffer ( ModelViewerData.MainWindowFramebuffer );
		ModelViewerData.MainWindowFramebuffer = NULL;
		}
	uvec2 ClientAreaDimensions;
	crGetWindowClientAreaDimensions ( Handle, &ClientAreaDimensions );
	crFramebufferDescriptor FramebufferDescriptor = { 0 };
	FramebufferDescriptor.ColorAttachments = 1;
	FramebufferDescriptor.ColorAttachmentFormat = crPixelFormat_RedGreenBlueAlpha8888;
	FramebufferDescriptor.DepthEnabled = true;
	FramebufferDescriptor.DepthFormat = crPixelFormat_DepthComponent;
	FramebufferDescriptor.Dimensions = ClientAreaDimensions;
	FramebufferDescriptor.ClearDepth = 1.0f;
	math_vec4_set ( &FramebufferDescriptor.ClearColor, 0.0f, 0.0f, 0.0f, 1.0f );

	ModelViewerData.MainWindowFramebuffer = crCreateFramebuffer ( FramebufferDescriptor );
	if ( ( ClientAreaDimensions.x != 0 ) && ( ClientAreaDimensions.y != 0 ) )
		{
		float AspectRatio = ( float ) ClientAreaDimensions.x / ( float ) ClientAreaDimensions.y;
		for ( unsigned CameraDescriptorIndex = 0; CameraDescriptorIndex < ModelViewerData.CameraCount; ++CameraDescriptorIndex )
			ModelViewerData.Cameras[CameraDescriptorIndex].PerspectiveParameters.AspectRatio = AspectRatio;
		SetCameraPerspectiveAspectRatio ( &ModelViewerData.MainCamera, AspectRatio );
		UpdateCameraMatrices ( &ModelViewerData.MainCamera );
		}
	ModelViewerData.ForceRenderCommandUpdate = true;
	}

static bool InitializeRenderer ( void )
	{
	// Create rendering window and framebuffer
	crRendererConfiguration Configuration = { 0 };
	crSetConfigurationToDefault ( &Configuration );
	Configuration.InitialWindowDescriptor.Fullscreen = false;
	Configuration.InitialWindowDescriptor.Position.x = 100;
	Configuration.InitialWindowDescriptor.Position.y = 100;
	Configuration.InitialWindowDescriptor.Size.x = 1920;
	Configuration.InitialWindowDescriptor.Size.y = 1080;
	Configuration.InitialWindowDescriptor.Resizable = true;
	Configuration.InitialWindowDescriptor.Title = "Model viewer";
	Configuration.DepthBits = 24;
	Configuration.VSyncEnabled = true;
	if ( crInitialize ( Configuration ) == false )
		return false;

	crWindowManagerCallbacks Callbacks = { 0 };
	Callbacks.WindowClosed = WindowClosed_Callback;
	Callbacks.KeyStateChanged = KeyStateChanged_Callback;
	Callbacks.WindowResized = WindowResized_Callback;
	Callbacks.MouseMoved = MouseMoved_Callback;
	crSetWindowManagerCallbacks ( Callbacks );

	uvec2 ClientAreaDimensions;
	crGetWindowClientAreaDimensions ( crGetMainWindowHandle(), &ClientAreaDimensions );

	crFramebufferDescriptor FramebufferDescriptor = { 0 };
	FramebufferDescriptor.ColorAttachments = 1;
	FramebufferDescriptor.ColorAttachmentFormat = crPixelFormat_RedGreenBlueAlpha8888;
	FramebufferDescriptor.DepthEnabled = true;
	FramebufferDescriptor.DepthFormat = crPixelFormat_DepthComponent;
	FramebufferDescriptor.Dimensions = ClientAreaDimensions;
	FramebufferDescriptor.ClearDepth = 1.0f;
	math_vec4_set ( &FramebufferDescriptor.ClearColor, 0.0f, 0.0f, 0.0f, 1.0f );

	ModelViewerData.MainWindowFramebuffer = crCreateFramebuffer ( FramebufferDescriptor );
	if ( !ModelViewerData.MainWindowFramebuffer )
		return false;
	return true;
	}

static void UnloadScene ( void )
	{
	LOG_DEBUG ( "Unloading scene" );
	ResourceHub_DestroyAll();
	DestroySkeletonRenderData ( &ModelViewerData.SkeletonRenderData );
	DestroyModelRenderData ( &ModelViewerData.ModelRenderData );
	ModelViewerData.CurrentAnimationHandle = ResourceHandle_Invalid;
	for ( unsigned Index = 0; Index < ModelViewerData.CameraCount; ++Index )
		{
		DestroyCameraDescriptor ( &ModelViewerData.Cameras[Index] );
		}
	SAFE_DEL_C ( ModelViewerData.Cameras );
	ModelViewerData.CameraCapacity = ModelViewerData.CameraCount = 0;
	}

static bool LoadScene ( const char *Filename )
	{
	UnloadScene();
	LOG_DEBUG ( "Loading scene from '%s'", Filename );

	struct DataFileContentDescriptor *Descriptors = NULL;
	unsigned DescriptorCount = 0;

	if ( LoadModelFile ( Filename, &Descriptors, &DescriptorCount ) == false )
		{
		LOG_ERROR ( "Unable to load model" );
		goto OnError;
		}

	if ( ( DescriptorCount == 0 ) || ( Descriptors[0].NodeTree.NodeCount == 0 ) || ( Descriptors[0].MeshCount == 0 ) )
		{
		LOG_ERROR ( "Missing data in loaded model file" );
		goto OnError;
		}

	// Load all data referenced in the main file
	struct ModelDescriptor NewModelDescriptor = { 0 };
	NewModelDescriptor.MeshCount = Descriptors[0].MeshCount;
	NewModelDescriptor.Meshes = Descriptors[0].Meshes;
	NewModelDescriptor.Name = ( char * ) Descriptors[0].Filename;
	NewModelDescriptor.NodeTree = Descriptors[0].NodeTree;
	NewModelDescriptor.MeshNodePairs = Descriptors[0].MeshNodePairs;
	NewModelDescriptor.MeshNodePairCount = Descriptors[0].MeshNodePairCount;
	CalculateModelDescriptorAABB ( &NewModelDescriptor );
	ResourceHandle ModelResourceHandle = ResourceHub_CreateEntry ( ResourceType_Model, Descriptors[0].Filename );
	assert ( ModelResourceHandle != ResourceHandle_Invalid );
	ResourceHub_SetModelDescriptor ( ModelResourceHandle, &NewModelDescriptor );

	for ( unsigned DataFileIndex = 0; DataFileIndex < DescriptorCount; ++DataFileIndex )
		{
		if ( Descriptors[DataFileIndex].CameraCount != 0 )
			{
			if ( Array_EnsureFreeSpace ( ( void ** ) &ModelViewerData.Cameras, ModelViewerData.CameraCount, &ModelViewerData.CameraCapacity, sizeof ( struct CameraDescriptor ), Descriptors[DataFileIndex].CameraCount, false ) == false )
				goto OnError;
			for ( unsigned Index = 0; Index < Descriptors[DataFileIndex].CameraCount; ++Index )
				{
				CopyCameraDescriptor ( &ModelViewerData.Cameras[ModelViewerData.CameraCount], &Descriptors[DataFileIndex].Cameras[Index] );
				if ( ( Descriptors[DataFileIndex].Cameras[Index].CameraName != NULL ) && ( ModelViewerData.Cameras[ModelViewerData.CameraCount].CameraName == NULL ) )
					goto OnError;
				++ModelViewerData.CameraCount;
				}
			}

		for ( unsigned Index = 0; Index < Descriptors[DataFileIndex].TextureCount; ++Index )
			{
			ResourceHandle NewResource = ResourceHub_CreateEntry ( ResourceType_Texture, Descriptors[DataFileIndex].Textures[Index].TextureName );
			assert ( NewResource != ResourceHandle_Invalid );
			ResourceHub_SetTextureDescriptor ( NewResource, &Descriptors[DataFileIndex].Textures[Index] );
			}

		for ( unsigned Index = 0; Index < Descriptors[DataFileIndex].MaterialCount; ++Index )
			{
			ResourceHandle NewResource = ResourceHub_CreateEntry ( ResourceType_Material, Descriptors[DataFileIndex].Materials[Index].MaterialName );
			assert ( NewResource != ResourceHandle_Invalid );
			ResourceHub_SetMaterialDescriptor ( NewResource, &Descriptors[DataFileIndex].Materials[Index] );
			}

		for ( unsigned Index = 0; Index < Descriptors[DataFileIndex].MeshCount; ++Index )
			{
			ResourceHandle NewResource = ResourceHub_CreateEntry ( ResourceType_Mesh, Descriptors[DataFileIndex].Meshes[Index].MeshName );
			assert ( NewResource != ResourceHandle_Invalid );
			ResourceHub_SetMeshDescriptor ( NewResource, &Descriptors[DataFileIndex].Meshes[Index] );
			}

		for ( unsigned Index = 0; Index < Descriptors[DataFileIndex].AnimationCount; ++Index )
			{
			ResourceHandle NewResource = ResourceHub_CreateEntry ( ResourceType_Animation, Descriptors[DataFileIndex].Animations[Index].AnimationName );
			assert ( NewResource != ResourceHandle_Invalid );
			ResourceHub_SetAnimationDescriptor ( NewResource, &Descriptors[DataFileIndex].Animations[Index] );
			}

		DestroyDataFileContentDescriptor ( &Descriptors[DataFileIndex] );
		}
	SAFE_DEL_C ( Descriptors );
	DescriptorCount = 0;

	LOG_DEBUG ( "Model loaded" );
	const struct ModelData *ModelData = ResourceHub_GetModelData ( ModelResourceHandle );
	if ( ModelData == NULL )
		{
		LOG_ERROR ( "Unable to get model data" );
		goto OnError;
		}
	if ( BuildModelRenderData ( &ModelViewerData.ModelRenderData, ModelData ) == false )
		{
		LOG_ERROR ( "Unable to build model render data" );
		goto OnError;
		}

	// Set window aspect ratio for all cameras
	AddDefaultCamera();
	float AspectRatio = 0.0f;
	if ( ClientAreaAspectRatio ( &AspectRatio ) )
		{
		for ( unsigned CameraDescriptorIndex = 0; CameraDescriptorIndex < ModelViewerData.CameraCount; ++CameraDescriptorIndex )
			ModelViewerData.Cameras[CameraDescriptorIndex].PerspectiveParameters.AspectRatio = AspectRatio;
		}
	SetCurrentCameraIndex ( 0 );

	ModelViewerData.CurrentAnimationHandle = ResourceHub_GetResourceByTypeAndIndex ( ResourceType_Animation, 0 );
	if ( ModelViewerData.CurrentAnimationHandle != ResourceHandle_Invalid )
		{
		if ( SetModelRenderDataAnimation ( &ModelViewerData.ModelRenderData, ResourceHub_GetAnimationDescriptor ( ModelViewerData.CurrentAnimationHandle ) ) == false )
			{
			LOG_ERROR ( "Animation is not compatible with this model" );
			ModelViewerData.CurrentAnimationHandle = ResourceHandle_Invalid;
			}
		}

	BuildSkeletonRenderData ( &ModelViewerData.SkeletonRenderData, &ModelViewerData.ModelRenderData );
	UpdateSkeletonRenderDataWithCamera ( &ModelViewerData.SkeletonRenderData, &ModelViewerData.MainCamera );
	UpdateModelRenderDataWithCamera ( &ModelViewerData.ModelRenderData, &ModelViewerData.MainCamera );
	return true;

OnError:
	DestroyModelRenderData ( &ModelViewerData.ModelRenderData );
	ModelViewerData.CurrentAnimationHandle = ResourceHandle_Invalid;
	for ( unsigned DataFileIndex = 0; DataFileIndex < DescriptorCount; ++DataFileIndex )
		DestroyDataFileContentDescriptor ( &Descriptors[DataFileIndex] );
	free ( Descriptors );
	return false;
	}

int main ( int argc, char *argv[] )
	{
	math_vec3_set ( &ModelViewerData.BaseTransform.Position, 0.0f, 0.0f, 0.0f );
	ModelViewerData.BaseTransform.Orientation = MATH_QUAT_IDENTITY;
	ModelViewerData.Options.AutoFit = true;
	UpdateCachedValues ( &ModelViewerData.BaseTransform );

	if ( InitializeRenderer() == false )
		return -1;

	if ( cuiInitializeWithArgs ( argc, argv ) == false )
		return -1;

	if ( LoadScene ( TEST_FILENAME ) == false )
		return -1;

	CameraInput_Initialize ( &ModelViewerData.MainCamera );
	CameraInput_SetMouseViewEnabled ( false );

	double LastEndFrameSeconds = Platform_GetPerformanceCurrentTime();
	double TotalDelta = 0.0;
	while ( ModelViewerData.ShouldQuit == false )
		{
		// World tick
		double Seconds = Platform_GetPerformanceCurrentTime();
		double TimeDelta = Seconds - LastEndFrameSeconds;
		if ( TimeDelta == 0.0 )
			TimeDelta = 0.01;
		LastEndFrameSeconds = Seconds;
		TotalDelta += TimeDelta;

		CameraInput_ProcessCameraMovement ( TimeDelta );

		if ( ModelViewerData.MainCamera.Transform.CachedValues.Dirty )
			{
			UpdateCameraMatrices ( &ModelViewerData.MainCamera );
			ModelViewerData.ForceRenderCommandUpdate = true;
			}

		if ( ModelViewerData.CurrentAnimationHandle != ResourceHandle_Invalid )
			{
			UpdateModelRenderDataWithAnimationTime ( &ModelViewerData.ModelRenderData, TotalDelta );
			}

		// Updating rendering data, if needed
		if ( ModelViewerData.ForceRenderCommandUpdate )
			{
			UpdateModelRenderDataWithCamera ( &ModelViewerData.ModelRenderData, &ModelViewerData.MainCamera );
			UpdateSkeletonRenderDataWithCamera ( &ModelViewerData.SkeletonRenderData, &ModelViewerData.MainCamera );
			ModelViewerData.ForceRenderCommandUpdate = false;
			}
		if ( ModelViewerData.Options.ShowSkeleton )
			UpdateSkeletonRenderData ( &ModelViewerData.SkeletonRenderData );

		// Actually rendering the frame
		char TempString[256];
		snprintf ( TempString, 256, "%f %f %f", ModelViewerData.MainCamera.Transform.Position.x, ModelViewerData.MainCamera.Transform.Position.y, ModelViewerData.MainCamera.Transform.Position.z );
		crSetWindowTitle ( crGetMainWindowHandle(), TempString );

		crStartRenderToWindow ( crGetMainWindowHandle() );
		crClearFramebufferWithDefaultValues ( ModelViewerData.MainWindowFramebuffer );
		RenderModel ( &ModelViewerData.ModelRenderData );
		if ( ModelViewerData.Options.ShowSkeleton )
			RenderSkeleton ( &ModelViewerData.SkeletonRenderData );

		crDisplayFramebuffer ( ModelViewerData.MainWindowFramebuffer, crGetMainWindowHandle() );
		crDisplayWindow ( crGetMainWindowHandle() );
		crUpdateWindows();
		}

	UnloadScene();
	return 0;
	}

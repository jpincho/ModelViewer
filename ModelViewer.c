#include <Platform/Platform.h>
#include <Platform/Array.h>
#include <Platform/PlatformTime.h>
#include <Platform/Logger.h>
#include <C_CrossRenderer/CrossRenderer.h>
#include <CrossUI/CrossUI.h>
#include "ResourceLoading/ResourceHub.h"
#include "ResourceLoading/DataFileContentDescriptor.h"
#include "Camera.h"
#include "EventDispatcher.h"
#include "CameraInput.h"
#include "Utils.h"
#include "ModelRenderData.h"
#include "RenderScene.h"

static struct
	{
	crFramebufferHandle MainWindowFramebuffer;
	bool ShouldQuit;
	bool ForceRenderCommandUpdate;
	ivec2 LastMousePosition;
	bool HaveLastMousePosition;
	ResourceHandle CurrentAnimationHandle;
	struct ModelRenderData ModelRenderData;
	struct BaseTransform BaseTransform;
	Array Cameras;
	unsigned CurrentCameraIndex;
	struct CameraData MainCamera;
	struct
		{
		bool AutoFit;
		bool Wireframe, ShowSkeleton;
		} Options;
	struct RenderScene RenderScene;
	} ModelViewerData = {0};

const char *TestFilenames[] = {MODEL_PATH "/GLTF/Character1/untitled.gltf",
                               MODEL_PATH "/GLTF/buster_drone/busterDrone.gltf",
                               MODEL_PATH "/Intel Models/main_sponza/NewSponza_Main_glTF_003.gltf",
                               MODEL_PATH "/Cathedral/TutorialCathedral.fbx",
                              };
const unsigned TestFilenameCount = sizeof ( TestFilenames ) / sizeof ( char* );
int CurrentFilenameIndex;

static void UnloadScene ( void );
static bool LoadScene ( const char *Filename );
static void AutoFit ( void );

static void ResetCurrentCamera ( void )
	{
	if ( ModelViewerData.Cameras.Count == 0 )
		return;

	BuildCameraDataFromDescriptor ( Array_GetElement ( &ModelViewerData.Cameras, struct CameraDescriptor, ModelViewerData.CurrentCameraIndex ), &ModelViewerData.MainCamera );
	ModelViewerData.MainCamera.Transform.CachedValues.Dirty = true;
	if ( ( ModelViewerData.CurrentCameraIndex == ModelViewerData.Cameras.Count - 1 ) && ( ModelViewerData.Options.AutoFit ) )
		AutoFit();
	else
		{
		RenderScene_SetBaseTransform ( &ModelViewerData.RenderScene, &ModelViewerData.BaseTransform, 1.0f );
		UpdateModelRenderDataWithTransform ( &ModelViewerData.ModelRenderData, &ModelViewerData.BaseTransform, 1.0f );
		}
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
	Array_AddAtEnd ( &ModelViewerData.Cameras, &NewCameraDescriptor );
	}

static void SetCurrentCameraIndex ( const unsigned Index )
	{
	if ( Index >= ModelViewerData.Cameras.Count )
		return;

	ModelViewerData.CurrentCameraIndex = Index;
	struct CameraDescriptor *CurrentCamera = ( struct CameraDescriptor* ) Array_GetPointerToElement ( &ModelViewerData.Cameras, ModelViewerData.CurrentCameraIndex );
	LOG_DEBUG ( "Camera set to index %u ('%s')", ModelViewerData.CurrentCameraIndex, CurrentCamera->CameraName != NULL ? CurrentCamera->CameraName : "" );
	ResetCurrentCamera();
	}

static void ToggleAutoFit ( void )
	{
	ModelViewerData.Options.AutoFit = !ModelViewerData.Options.AutoFit;
	LOG_DEBUG ( "AutoFit: %d", ModelViewerData.Options.AutoFit );
	if ( ModelViewerData.CurrentCameraIndex == ModelViewerData.Cameras.Count - 1 )
		{
		ResetCurrentCamera();
		}
	}

static void AutoFit ( void )
	{
	float Scale = 1.0f;
	AdjustToFit ( ModelViewerData.ModelRenderData.OriginalModelData->AABBox, &ModelViewerData.MainCamera, &Scale );
	RenderScene_SetBaseTransform ( &ModelViewerData.RenderScene, &ModelViewerData.BaseTransform, Scale );
	LOG_DEBUG ( "While autofitting, scale set to %.02f, camera moved to %f %f %f", Scale, ModelViewerData.MainCamera.Transform.Position.x, ModelViewerData.MainCamera.Transform.Position.y, ModelViewerData.MainCamera.Transform.Position.z );
	}

static void KeyStateChanged_Callback ( const crWindowHandle Handle, const crKeyCode KeyCode, const bool State )
	{
	static bool LeftCtrlPressed = false, RightCtrlPressed = false;
	static bool OPressed = false, F1Pressed = false, F2Pressed = false, F3Pressed = false, F12Pressed = false;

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
				{
				struct RenderSceneOptions Options = RenderScene_GetOptions ( &ModelViewerData.RenderScene );
				Options.Wireframe = !Options.Wireframe;
				RenderScene_SetOptions ( &ModelViewerData.RenderScene, Options );
				}
			F1Pressed = State;
			break;
			}
		case crKeyCode_F2:
			{
			if ( ( State == true ) && ( F2Pressed == false ) )
				{
				struct RenderSceneOptions Options = RenderScene_GetOptions ( &ModelViewerData.RenderScene );
				Options.Skeleton = !Options.Skeleton;
				RenderScene_SetOptions ( &ModelViewerData.RenderScene, Options );
				}
			F2Pressed = State;
			break;
			}
		case crKeyCode_F3:
			{
			if ( ( State == true ) && ( F3Pressed == false ) && ( ModelViewerData.Cameras.Count != 0 ) )
				SetCurrentCameraIndex ( ( ModelViewerData.CurrentCameraIndex + 1 ) % ModelViewerData.Cameras.Count );
			F3Pressed = State;
			break;
			}
		case crKeyCode_F4:
			{
			if ( ( State == true ) && ( ModelViewerData.Cameras.Count != 0 ) )
				ToggleAutoFit();
			break;
			}
		case crKeyCode_F12:
			{
			if ( ( State == true ) && ( F12Pressed == false ) && ( TestFilenameCount != 0 ) )
				{
				UnloadScene();
				CurrentFilenameIndex++;
				CurrentFilenameIndex %= TestFilenameCount;
				if ( LoadScene ( TestFilenames[CurrentFilenameIndex] ) == false )
					LOG_ERROR ( "Unable to load model" );
				}
			F12Pressed = State;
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
	UNUSED ( NewSize );
	uvec2 ClientAreaDimensions;
	crGetWindowClientAreaDimensions ( Handle, &ClientAreaDimensions );

	if ( ( ClientAreaDimensions.x == 0 ) || ( ClientAreaDimensions.y == 0 ) )
		return;
	if ( ModelViewerData.MainWindowFramebuffer != NULL )
		{
		crDeleteFramebuffer ( ModelViewerData.MainWindowFramebuffer );
		ModelViewerData.MainWindowFramebuffer = crFramebufferHandle_Invalid;
		}
	crFramebufferDescriptor FramebufferDescriptor = { 0 };
	FramebufferDescriptor.ColorAttachments = 1;
	FramebufferDescriptor.ColorAttachmentFormat = crPixelFormat_RedGreenBlueAlpha8888;
	FramebufferDescriptor.DepthEnabled = true;
	FramebufferDescriptor.DepthFormat = crPixelFormat_DepthComponent;
	FramebufferDescriptor.Dimensions = ClientAreaDimensions;
	FramebufferDescriptor.ClearDepth = 1.0f;
	math_vec4_set ( &FramebufferDescriptor.ClearColor, 0.0f, 0.0f, 0.0f, 1.0f );

	ModelViewerData.MainWindowFramebuffer = crCreateFramebuffer ( FramebufferDescriptor );
	ASSERT_FAIL ( ModelViewerData.MainWindowFramebuffer != crFramebufferHandle_Invalid );
	if ( ( ClientAreaDimensions.x != 0 ) && ( ClientAreaDimensions.y != 0 ) )
		{
		float AspectRatio = ( float ) ClientAreaDimensions.x / ( float ) ClientAreaDimensions.y;
		for ( unsigned CameraDescriptorIndex = 0; CameraDescriptorIndex < ModelViewerData.Cameras.Count; ++CameraDescriptorIndex )
			{
			struct CameraDescriptor *CurrentCamera = ( struct CameraDescriptor * ) Array_GetPointerToElement ( &ModelViewerData.Cameras, CameraDescriptorIndex );
			CurrentCamera->PerspectiveParameters.AspectRatio = AspectRatio;
			}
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
	RenderScene_Destroy ( &ModelViewerData.RenderScene );
	ResourceHub_DestroyAll();
	DestroyModelRenderData ( &ModelViewerData.ModelRenderData );
	ModelViewerData.CurrentAnimationHandle = ResourceHandle_Invalid;
	Array_Destroy ( &ModelViewerData.Cameras );
	}

static bool LoadScene ( const char *Filename )
	{
	UnloadScene();
	LOG_DEBUG ( "Loading scene from '%s'", Filename );

	Array DescriptorArray;
	Array_Initialize ( &DescriptorArray, sizeof ( struct DataFileContentDescriptor ) );
	DescriptorArray.DefaultDestroyElementCallback = ( Array_DestroyElementCallback ) DestroyDataFileContentDescriptor;
	//DescriptorArray.DefaultCopyElementCallback = CopyDataFileContentDescriptor;

	if ( LoadModelFile ( Filename, &DescriptorArray ) == false )
		{
		LOG_ERROR ( "Unable to load model" );
		goto OnError;
		}

	if ( DescriptorArray.Count == 0 )
		{
		LOG_ERROR ( "Missing data in loaded model file" );
		goto OnError;
		}

	struct DataFileContentDescriptor *Descriptor = ( struct DataFileContentDescriptor * ) Array_GetPointerToElement ( &DescriptorArray, 0 );
	if ( ( Descriptor->NodeTree.NodeCount == 0 ) || ( Descriptor->MeshCount == 0 ) )
		{
		LOG_ERROR ( "Missing data in loaded model file" );
		goto OnError;
		}

	// Load all data referenced in the main file
	struct ModelDescriptor NewModelDescriptor = { 0 };
	NewModelDescriptor.MeshCount = Descriptor->MeshCount;
	NewModelDescriptor.Meshes = Descriptor->Meshes;
	NewModelDescriptor.Name = ( char * ) Descriptor->Filename;
	NewModelDescriptor.NodeTree = Descriptor->NodeTree;
	NewModelDescriptor.MeshNodePairs = Descriptor->MeshNodePairs;
	NewModelDescriptor.MeshNodePairCount = Descriptor->MeshNodePairCount;
	CalculateModelDescriptorAABB ( &NewModelDescriptor );
	ResourceHandle ModelResourceHandle = ResourceHub_CreateEntry ( ResourceType_Model, Descriptor->Filename );
	ASSERT_FAIL ( ModelResourceHandle != ResourceHandle_Invalid );
	ResourceHub_SetModelDescriptor ( ModelResourceHandle, &NewModelDescriptor );

	for ( unsigned DataFileIndex = 0; DataFileIndex < DescriptorArray.Count; ++DataFileIndex )
		{
		struct DataFileContentDescriptor *CurrentDescriptor = ( struct DataFileContentDescriptor * ) Array_GetPointerToElement ( &DescriptorArray, DataFileIndex );
		if ( CurrentDescriptor->CameraCount != 0 )
			{
			if ( Array_EnsureFreeSpace ( &ModelViewerData.Cameras, CurrentDescriptor->CameraCount, false ) == false )
				goto OnError;
			for ( unsigned Index = 0; Index < CurrentDescriptor->CameraCount; ++Index )
				{
				Array_AddAtEnd ( &ModelViewerData.Cameras, &CurrentDescriptor->Cameras[Index] );
				}
			}

		for ( unsigned Index = 0; Index < CurrentDescriptor->TextureCount; ++Index )
			{
			ResourceHandle NewResource = ResourceHub_CreateEntry ( ResourceType_Texture, CurrentDescriptor->Textures[Index].TextureName );
			ASSERT_FAIL ( NewResource != ResourceHandle_Invalid );
			ResourceHub_SetTextureDescriptor ( NewResource, &CurrentDescriptor->Textures[Index] );
			}

		for ( unsigned Index = 0; Index < CurrentDescriptor->MaterialCount; ++Index )
			{
			ResourceHandle NewResource = ResourceHub_CreateEntry ( ResourceType_Material, CurrentDescriptor->Materials[Index].MaterialName );
			ASSERT_FAIL ( NewResource != ResourceHandle_Invalid );
			ResourceHub_SetMaterialDescriptor ( NewResource, &CurrentDescriptor->Materials[Index] );
			}

		for ( unsigned Index = 0; Index < CurrentDescriptor->MeshCount; ++Index )
			{
			ResourceHandle NewResource = ResourceHub_CreateEntry ( ResourceType_Mesh, CurrentDescriptor->Meshes[Index].MeshName );
			ASSERT_FAIL ( NewResource != ResourceHandle_Invalid );
			ResourceHub_SetMeshDescriptor ( NewResource, &CurrentDescriptor->Meshes[Index] );
			}

		for ( unsigned Index = 0; Index < CurrentDescriptor->AnimationCount; ++Index )
			{
			ResourceHandle NewResource = ResourceHub_CreateEntry ( ResourceType_Animation, CurrentDescriptor->Animations[Index].AnimationName );
			ASSERT_FAIL ( NewResource != ResourceHandle_Invalid );
			ResourceHub_SetAnimationDescriptor ( NewResource, &CurrentDescriptor->Animations[Index] );
			}

		DestroyDataFileContentDescriptor ( CurrentDescriptor );
		}

	Array_Destroy ( &DescriptorArray );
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
	LOG_DEBUG ( "Model data built" );

	// Set window aspect ratio for all cameras
	LOG_DEBUG ( "Configuring cameras" );
	AddDefaultCamera();
	float AspectRatio = 0.0f;
	if ( ClientAreaAspectRatio ( &AspectRatio ) )
		{
		for ( unsigned CameraDescriptorIndex = 0; CameraDescriptorIndex < ModelViewerData.Cameras.Count; ++CameraDescriptorIndex )
			{
			struct CameraDescriptor *Descriptor = ( struct CameraDescriptor * ) Array_GetPointerToElement ( &ModelViewerData.Cameras, CameraDescriptorIndex );
			Descriptor->PerspectiveParameters.AspectRatio = AspectRatio;
			}
		}
	SetCurrentCameraIndex ( 0 );

	// Form the scene
	LOG_DEBUG ( "Setting up the scene" );
	RenderScene_SetNodeTree ( &ModelViewerData.RenderScene, &ModelData->NodeTree );
	RenderScene_SetCamera ( &ModelViewerData.RenderScene, &ModelViewerData.MainCamera );
	const struct ModelDescriptor *ModelDescriptor = ResourceHub_GetModelDescriptor ( ModelResourceHandle );
	ModelViewerData.RenderScene.Camera = &ModelViewerData.MainCamera;
	for ( unsigned PairIndex = 0; PairIndex < ModelData->MeshNodePairCount; ++PairIndex )
		{
		ResourceHandle MeshHandle = ResourceHub_FindResource ( ResourceType_Mesh, ModelDescriptor->Meshes[ModelData->MeshNodePairs[PairIndex].MeshIndex].MeshName );
		ASSERT_FAIL ( MeshHandle != ResourceHandle_Invalid );
		const struct MeshData *MeshData = ResourceHub_GetMeshData ( MeshHandle );
		ASSERT_FAIL ( MeshData != NULL );
		RenderScene_AddMesh ( &ModelViewerData.RenderScene, ModelData->MeshNodePairs[PairIndex].NodeIndex, MeshData );
		}

	LOG_DEBUG ( "Setting animation" );
	ModelViewerData.CurrentAnimationHandle = ResourceHub_GetResourceByTypeAndIndex ( ResourceType_Animation, 0 );
	if ( ModelViewerData.CurrentAnimationHandle != ResourceHandle_Invalid )
		{
		struct AnimationDescriptor *AnimationDescriptor = ResourceHub_GetAnimationDescriptor ( ModelViewerData.CurrentAnimationHandle );
		if ( AnimationDescriptor == NULL )
			goto OnError;
		RenderScene_SetAnimation ( &ModelViewerData.RenderScene, AnimationDescriptor );
		}

	return true;

OnError:
	DestroyModelRenderData ( &ModelViewerData.ModelRenderData );
	ModelViewerData.CurrentAnimationHandle = ResourceHandle_Invalid;
	Array_Destroy ( &DescriptorArray );
	return false;
	}

int main ( int argc, char *argv[] )
	{
	Array_Initialize ( &ModelViewerData.Cameras, sizeof ( struct CameraDescriptor ) );
	ModelViewerData.Cameras.DefaultCopyElementCallback = ( Array_CopyElementCallback ) CopyCameraDescriptor;
	ModelViewerData.Cameras.DefaultDestroyElementCallback = ( Array_DestroyElementCallback ) DestroyCameraDescriptor;

	math_vec3_set ( &ModelViewerData.BaseTransform.Position, 0.0f, 0.0f, 0.0f );
	ModelViewerData.BaseTransform.Orientation = MATH_QUAT_IDENTITY;
	ModelViewerData.Options.AutoFit = true;
	BaseTransform_UpdateCachedValues ( &ModelViewerData.BaseTransform );
	RenderScene_Initialize ( &ModelViewerData.RenderScene );

	if ( InitializeRenderer() == false )
		return -1;

	if ( cuiInitializeWithArgs ( argc, argv ) == false )
		return -1;


	if ( LoadScene ( TestFilenames[CurrentFilenameIndex] ) == false )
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

		/*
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
					ModelViewerData.ForceRenderCommandUpdate = false;
					}

				// Actually rendering the frame
				char TempString[256];
				snprintf ( TempString, 256, "%f %f %f", ModelViewerData.MainCamera.Transform.Position.x, ModelViewerData.MainCamera.Transform.Position.y, ModelViewerData.MainCamera.Transform.Position.z );
				crSetWindowTitle ( crGetMainWindowHandle(), TempString );

				crStartRenderToWindow ( crGetMainWindowHandle() );
				crClearFramebufferWithDefaultValues ( ModelViewerData.MainWindowFramebuffer );
				RenderModel ( &ModelViewerData.ModelRenderData );
		*/
		if ( ModelViewerData.MainCamera.Transform.CachedValues.Dirty )
			{
			UpdateCameraMatrices ( &ModelViewerData.MainCamera );
			ModelViewerData.ForceRenderCommandUpdate = true;
			char TempString[256];
			snprintf ( TempString, 256, "%f %f %f", ModelViewerData.MainCamera.Transform.Position.x, ModelViewerData.MainCamera.Transform.Position.y, ModelViewerData.MainCamera.Transform.Position.z );
			crSetWindowTitle ( crGetMainWindowHandle(), TempString );
			}

		if ( ModelViewerData.CurrentAnimationHandle != ResourceHandle_Invalid )
			{
			RenderScene_UpdateAnimationTime ( &ModelViewerData.RenderScene, TotalDelta );
			}
		crStartRenderToWindow ( crGetMainWindowHandle() );
		crClearFramebufferWithDefaultValues ( ModelViewerData.MainWindowFramebuffer );
		RenderScene_Render ( &ModelViewerData.RenderScene );

		crDisplayFramebuffer ( ModelViewerData.MainWindowFramebuffer, crGetMainWindowHandle() );
		crDisplayWindow ( crGetMainWindowHandle() );
		crUpdateWindows();
		}

	RenderScene_Destroy ( &ModelViewerData.RenderScene );
	UnloadScene();
	return 0;
	}

#pragma once
#include "ResourceLoading/AnimationDescriptor.h"
#include "ResourceLoading/MeshDescriptor.h"
#include "ResourceLoading/NodeTree.h"

struct AnimatorData
	{
	struct
		{
		const struct AnimationDescriptor *Animation;
		const struct NodeTree *NodeTree;
		} InputData;

	struct
		{
		int *NodeToTrack;
		mat4 *NodeMatrices;
		} OutputData;

	float CurrentTime;
	};

bool IsAnimationCompatibleWithNodeTree ( const struct AnimationDescriptor *Animation, const struct NodeTree *NodeTree );
bool Animator_Setup ( struct AnimatorData *Animator, const struct AnimationDescriptor *Animation, const struct NodeTree *NodeTree );
void Animator_SetTime ( struct AnimatorData *Animator, const float Time );
void Animator_Destroy ( struct AnimatorData *Animator );
unsigned Animator_FillBoneMatrices ( const struct AnimatorData *Animator, mat4 *BoneMatrices, const unsigned BoneMatrixCount, const struct MeshBone *Bones, const unsigned BoneCount, const mat4 MeshWorld );
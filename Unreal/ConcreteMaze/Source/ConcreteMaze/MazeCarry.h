#pragma once
#include "CoreMinimal.h"
#include "MazeThings.h"

/** How one thing is carried and what using it looks like. Made by scripts/h12_carry.py, which also draws it, so change it there.
 * Points are on the model in cm, directions on the model or in view: forward, right, up. Everything is written for the right hand and mirrored for the left. */
struct FMazeCarry
{
	float Size;	// big things are carried smaller than they stand
	float P1[3], Along1[3], Knuckles1[3], Thick1;	// where the fist closes, which way the thumb and the knuckles point on the model, and how thick it is there
	float P2[3], Along2[3], Knuckles2[3], Thick2;	// the same for the other hand
	float At[3], Thumb[3], Front[3];	// in view: where the first fist is, and which way its thumb and knuckles point
	float At2[3], Thumb2[3], Front2[3];	// only when the other arm is held out by itself
	uint8 Two;	// 0 one hand, 1 both on a shaft, 2 one on either side
	bool bArm, bLeft, bMirrorX; uint8 Use; float Long;	// other arm held out while using; held in the left; which way it is mirrored; the motion and its seconds
};
enum EMazeUse : uint8 { Use_chop1, Use_hammer, Use_slash, Use_slashB, Use_reap, Use_stab1, Use_saw, Use_chop2, Use_pick2, Use_till2, Use_dig2, Use_rake2, Use_thrust2, Use_bow, Use_raise1, Use_shake1, Use_drink, Use_tip, Use_bite, Use_cob, Use_dangle, Use_scoop, Use_munch2, Use_drink2, Use_pail, Use_wrap, Use_dab, Use_strap, Use_inject, Use_pills, Use_rummage, Use_show, Use_hone, Use_throw, Use_scatter, Use_set1, Use_sethang, Use_hang1, Use_hang2, Use_set2, Use_heave2, Use_plant2, Use_stake2, Use_Count };
CONCRETEMAZE_API const FMazeCarry& MazeCarry(EMazeItem I);
/** Where the motion is at S from 0 to 1: forward right up, over the top, to the right, head to the right, slide along the shaft, other hand on, its own forward right up, turn of the chest. */
CONCRETEMAZE_API void MazeMove(uint8 Use, float S, float (&To)[12]);

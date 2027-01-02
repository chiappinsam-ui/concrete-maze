#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "MazeBody.generated.h"
class UAnimSequence; class USkeletalMesh;

/** What the player is doing this frame. Written by AMazeCharacter, read by the animation. */
struct FMazeMotion
{
	FVector2D Vel = FVector2D::ZeroVector;	// cm/s in the body's own space: X forward, Y right
	float Phase = 0.f;		// 0 right foot lands, .5 left foot lands
	float TurnPhase = 0.f, Turn = 0.f;	// stepping round on the spot
	float Hips = 0.f;	// hips and legs relative to where the player looks, degrees
	float Twist = 0.f, Pitch = 0.f;	// chest and head relative to the hips, degrees
	float Inside = 0.f;	// 1 when seen from the character's own eyes
	float TuckL = 0.f, TuckR = 0.f;	// arm pulled in because a wall is close
	bool bGround = true, bCrouch = false;
	float Torch = 0.f;	// 0 arm swings as usual, 1 holding the light out
	float Button = 0.f;	// thumb on the switch: 1 lifted off it, 0 resting, -1 pushed in
	FVector Grip = FVector::ZeroVector, Look = FVector(0.f, -1.f, 0.f);	// where the fist goes and where the beam points, in the mesh's space
	// Something in the hand, see AMazeHands: how far it is up, how thick it is, which hand, where the fist goes, which way the thumb and the knuckles point. Then the same for the other hand.
	float Item = 0.f, ItemThick = 1.5f; bool bItemLeft = false, bItemBoth = false; FVector ItemGrip = FVector::ZeroVector, ItemUp = FVector::UpVector, ItemFwd = FVector(0.f, -1.f, 0.f);
	float Item2 = 0.f, Item2Thick = 1.5f, ItemTwist = 0.f; FVector Item2Grip = FVector::ZeroVector, Item2Up = FVector::UpVector, Item2Fwd = FVector(0.f, -1.f, 0.f);
};

/** Bends of index, middle, ring and little finger at each of their three joints, then the thumb: how far it leans, which way round, and the bend of its end joint. Degrees.
 * For a fist also: each finger turned in against its neighbour, slanted, and its knuckle moved across (cm); the thumb and its end joint rolled over; and the root of the thumb moved along the hand, towards the thumb side and towards the palm (cm). */
struct FMazeFingers { float F[4][3]; float T[3]; float S[4][3] = {}; float Roll[2] = {}; float Base[3] = {}; };
/** How the hand holds the flashlight. Barrel centre from the wrist (along the hand, towards the palm), how far the barrel lies aslant, how far back along the barrel the hand sits so the thumb reaches the button, and the fingers. Fitted to the hand meshes: skin touches the barrel without going through it. */
struct FMazeGrip { float Out, Palm, Tilt, Back; FMazeFingers Hold, Fist; static const int32 N = 1; static const FMazeGrip Male, Female, Try[N]; static const FMazeGrip* Force; };
/** A hand closed round something, by how thick it is: where the middle of it is from the wrist (along the hand, towards the palm) and the fingers. Fitted to both hand meshes in scripts/h12_grips.py. */
struct FMazeWrap { float Thick, Out, Palm; FMazeFingers Fingers; static const int32 N = 6; static const FMazeWrap Male[N], Female[N]; };
/** A hand as modelled: which way it points, where the thumb and palm are. Barrel is the line the flashlight lies along. The poses are local rotations, three per finger and two for the thumb. */
struct FMazeHand { enum { Joints = 14 }; FQuat L = FQuat::Identity, H = FQuat::Identity; FVector Out = FVector::ForwardVector, Thumb = FVector::RightVector, Palm = FVector::UpVector, Barrel = FVector::RightVector; FQuat Fist[Joints], Loose[Joints], Hold[Joints], Lift[Joints], Press[Joints]; float FistAt[Joints][3] = {}; FTransform Torch; FMazeGrip G = FMazeGrip::Male;
	FQuat Wrap[FMazeWrap::N][Joints]; float WrapAt[FMazeWrap::N][3] = {};	// thickness, along the hand, towards the palm
	/** The fingers for something this thick, and where its middle goes. */
	FVector Around(float Thick, FQuat* To = nullptr) const; };

/** Blends the clips on the animation thread. */
USTRUCT()
struct FMazeAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()
	FMazeAnimProxy() {}
	FMazeAnimProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}
	virtual bool Evaluate(FPoseContext& Output) override;
	struct FClip { const UAnimSequence* Seq = nullptr; float Weight = 0.f, Time = 0.f; };
	TArray<FClip, TInlineAllocator<16>> Clips; FMazeMotion M; FMazeHand Hand, HandL; float Run = 0.f, Fast = 0.f;	// 1 running, 1 flat out
};

/** Drives one hazmat body: planted feet at any speed and direction, crouch, jump, fall, land, turning on the spot. */
UCLASS(Transient)
class CONCRETEMAZE_API UMazeAnim : public UAnimInstance
{
	GENERATED_BODY()
public:
	virtual void NativeUpdateAnimation(float Dt) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FMazeAnimProxy(this); }
	void SetBody(bool bInFemale);
	/** Ground covered by one full cycle (two steps) of what is playing now, cm. */
	float Stride() const { return StrideNow; }
	FMazeMotion M; FMazeHand Hand, HandL;
	float LandHard = 0.f; void Land(float Hard) { LandT = 0.f; LandHard = Hard; }
private:
	enum { Walk, Jog, Sprint, Crouch, Kinds }; enum { Idle, CrouchIdle, Turn, JumpUp, Fall, LandC, Extras };
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Loco; UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Extra;
	float W[Kinds * 8] = {}, XW[Extras] = {}, StrideNow = 300.f, IdleT = 0.f, AirT = 0.f, LandT = 9.f, CrouchA = 0.f, AirA = 0.f, MoveA = 0.f, K = 1.f; bool bRise = false;
	static float StrideOf(int32 Kind, int32 Dir, float K);
};

#include "MazeBody.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AttributesRuntime.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

static const TCHAR* KindName[] = { TEXT("Walk"), TEXT("Jog"), TEXT("Sprint"), TEXT("Crouch") };
static const TCHAR* DirName[] = { TEXT("F"), TEXT("R45"), TEXT("R90"), TEXT("R135"), TEXT("B"), TEXT("L135"), TEXT("L90"), TEXT("L45") };
static const TCHAR* ExtraName[] = { TEXT("Idle"), TEXT("CrouchIdle"), TEXT("Turn"), TEXT("JumpUp"), TEXT("Fall"), TEXT("Land") };

const FMazeGrip FMazeGrip::Male = { 5.5f, 2.1f, 68.f, 163.f, 5.2f, 3.0f, 4.7f, 1.f, 1.f };
const FMazeGrip FMazeGrip::Female = { 4.1f, 2.1f, 26.f, 134.f, 3.6f, 2.4f, 5.0f, 1.2f, 1.35f };
const FMazeGrip FMazeGrip::Try[FMazeGrip::N] = { { 4.3f, 2.3f, 22.f, 126.f, 3.4f, 3.0f, 5.2f, 1.22f, 1.3f }, { 4.3f, 2.3f, 22.f, 130.f, 3.9f, 4.0f, 5.2f, 1.22f, 1.4f }, { 4.1f, 2.1f, 26.f, 134.f, 3.6f, 2.4f, 5.0f, 1.2f, 1.35f }, { 4.4f, 2.2f, 26.f, 132.f, 4.4f, 3.2f, 5.0f, 1.2f, 1.45f } };
const FMazeGrip* FMazeGrip::Force = nullptr;
void UMazeAnim::SetBody(bool bF)
{
	const TCHAR* T = bF ? TEXT("Female") : TEXT("Male"); K = bF ? .95f : 1.f; Loco.SetNum(Kinds * 8); Extra.SetNum(Extras);
	auto Get = [T](const FString& N) { return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Maze/Characters/%s/Anims/A_%s_%s.A_%s_%s"), T, T, *N, T, *N)); };
	for (int32 I = 0; I < Kinds * 8; ++I) { const int32 D = I % 8; Loco[I] = I / 8 == Sprint && D > 1 && D < 7 ? Loco[Jog * 8 + D].Get() : Get(FString::Printf(TEXT("%s_%s"), KindName[I / 8], DirName[D])); }
	for (int32 I = 0; I < Extras; ++I) { Extra[I] = Get(ExtraName[I]); }
	Hand.G = FMazeGrip::Force ? *FMazeGrip::Force : bF ? FMazeGrip::Female : FMazeGrip::Male;
	// Measure the hand in the pose it was modelled in, so the torch sits in the fist on both bodies.
	const USkeletalMesh* Mesh = GetSkelMeshComponent() ? GetSkelMeshComponent()->GetSkeletalMeshAsset() : nullptr; if (!Mesh) { return; }
	const FReferenceSkeleton& R = Mesh->GetRefSkeleton(); auto Ref = [&R](const TCHAR* N) { const int32 B = R.FindBoneIndex(N); return B == INDEX_NONE ? FTransform::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(R, B); };
	const FTransform H = Ref(TEXT("hand_r")), F1 = Ref(TEXT("fingers_01_r")), F2 = Ref(TEXT("fingers_02_r")); Hand.H = H.GetRotation(); Hand.F1 = F1.GetRotation(); Hand.F2 = F2.GetRotation(); Hand.Th = Ref(TEXT("thumb_01_r")).GetRotation(); Hand.ThBase = Ref(TEXT("thumb_01_r")).GetLocation() - H.GetLocation(); Hand.ThDir = (bF ? FVector(.53f, -3.42f, -2.24f) : FVector(-1.04f, -4.01f, -3.64f)).GetSafeNormal();
	Hand.Out = (F1.GetLocation() - H.GetLocation()).GetSafeNormal(); Hand.Thumb = (FVector(0.f, -1.f, 0.f) - Hand.Out * -Hand.Out.Y).GetSafeNormal(); Hand.Palm = FVector::CrossProduct(Hand.Out, Hand.Thumb).GetSafeNormal(); if (Hand.Palm.X > 0.f) { Hand.Palm = -Hand.Palm; }
	const FTransform T0(FRotationMatrix::MakeFromYZ(-Hand.Thumb, -Hand.Palm).ToQuat(), H.GetLocation() + Hand.Out * Hand.G.Out + Hand.Palm * Hand.G.Palm); Hand.Torch = T0.GetRelativeTransform(H);
}
// Must match GA and gait() in scripts/h4_anim.py, which is where the clips are made.
float UMazeAnim::StrideOf(int32 Kind, int32 Dir, float K)
{
	static const float D[] = { 94.f, 320.f, 390.f, 144.f }; if (Kind == Sprint && Dir > 1 && Dir < 7) { Kind = Jog; }
	const float Th = Dir * 45.f; const bool bBack = Dir > 2 && Dir < 6; return D[Kind] * K * (1.f - .18f * FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Th))) - (bBack ? .24f : 0.f));
}
void UMazeAnim::NativeUpdateAnimation(float Dt)
{
	Super::NativeUpdateAnimation(Dt); if (Loco.Num() < Kinds * 8 || !Loco[0]) { return; }
	const float Speed = M.Vel.Size(); auto Ease = [Dt](float& V, float To, float Rate) { V += (To - V) * (1.f - FMath::Exp(-Rate * Dt)); };
	Ease(CrouchA, M.bCrouch ? 1.f : 0.f, 11.f); Ease(MoveA, FMath::Clamp((Speed - 12.f) / 90.f, 0.f, 1.f), Speed > 12.f ? 14.f : 11.f); Ease(AirA, M.bGround ? 0.f : 1.f, M.bGround ? 18.f : 13.f);

	// Which gait, and which two of the eight directions.
	float Kw[Kinds] = {}; const float J = FMath::Clamp((Speed - 150.f) / 250.f, 0.f, 1.f), Sp = FMath::Clamp((Speed - 500.f) / 230.f, 0.f, 1.f);
	Kw[Walk] = (1.f - J) * (1.f - CrouchA); Kw[Jog] = J * (1.f - Sp) * (1.f - CrouchA); Kw[Sprint] = Sp * (1.f - CrouchA); Kw[Crouch] = CrouchA;
	if (Speed > 12.f)
	{
		const float A = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(M.Vel.Y, M.Vel.X)) + 360.f, 360.f) / 45.f; const int32 D0 = int32(A) % 8, D1 = (D0 + 1) % 8; const float F = FMath::SmoothStep(0.f, 1.f, A - FMath::FloorToFloat(A));
		for (int32 I = 0; I < Kinds * 8; ++I) { const int32 D = I % 8; Ease(W[I], Kw[I / 8] * (D == D0 ? 1.f - F : D == D1 ? F : 0.f), 12.f); }
	}
	// Ground covered per cycle by the blend itself, so the planted foot stays put at every speed and angle.
	FVector2D Sum = FVector2D::ZeroVector; float Tot = 0.f;
	for (int32 I = 0; I < Kinds * 8; ++I) { const float Th = FMath::DegreesToRadians((I % 8) * 45.f); Sum += FVector2D(FMath::Cos(Th), FMath::Sin(Th)) * W[I] * StrideOf(I / 8, I % 8, K); Tot += W[I]; }
	StrideNow = Tot > .01f ? FMath::Max(Sum.Size() / Tot, 60.f) : 200.f;

	// One-shots.
	IdleT += Dt; if (!M.bGround) { AirT += Dt; LandT = 9.f; } else { AirT = 0.f; } LandT += Dt;
	const float LandLen = Extra[LandC] ? Extra[LandC]->GetPlayLength() : .5f, LandAt = .07f + LandT;
	const float LandW = LandAt < LandLen ? FMath::Clamp(LandHard * 1.5f, .35f, 1.f) * (1.f - FMath::SmoothStep(.6f, 1.f, LandAt / LandLen)) * FMath::Lerp(1.f, .30f, MoveA) * (1.f - CrouchA) * (1.f - AirA) : 0.f;
	const float RiseLen = Extra[JumpUp] ? Extra[JumpUp]->GetPlayLength() : .35f, RiseAt = .09f + AirT, FallA = FMath::SmoothStep(RiseLen * .7f, RiseLen + .12f, RiseAt);
	const float Ground = (1.f - AirA) * (1.f - LandW), Stand = Ground * (1.f - MoveA);

	FMazeAnimProxy& P = GetProxyOnGameThread<FMazeAnimProxy>(); P.M = M; P.Hand = Hand; P.Clips.Reset();
	auto Add = [&P](const UAnimSequence* S, float Weight, float Time) { if (S && Weight > .002f) { FMazeAnimProxy::FClip C; C.Seq = S; C.Weight = Weight; C.Time = Time; P.Clips.Add(C); } };
	if (Tot > .01f) { for (int32 I = 0; I < Kinds * 8; ++I) { if (Loco[I]) { Add(Loco[I], Ground * MoveA * W[I] / Tot, M.Phase * Loco[I]->GetPlayLength()); } } }
	auto Loop = [this](int32 I) { return Extra[I] ? FMath::Fmod(IdleT, Extra[I]->GetPlayLength()) : 0.f; };
	Add(Extra[Idle], Stand * (1.f - CrouchA) * (1.f - M.Turn), Loop(Idle)); Add(Extra[Turn], Stand * (1.f - CrouchA) * M.Turn, M.TurnPhase * (Extra[Turn] ? Extra[Turn]->GetPlayLength() : 0.f)); Add(Extra[CrouchIdle], Stand * CrouchA, Loop(CrouchIdle));
	Add(Extra[JumpUp], AirA * (1.f - FallA), FMath::Min(RiseAt, RiseLen)); Add(Extra[Fall], AirA * FallA, Loop(Fall)); Add(Extra[LandC], (1.f - AirA) * LandW, FMath::Min(LandAt, LandLen));
	float N = 0.f; for (const FMazeAnimProxy::FClip& C : P.Clips) { N += C.Weight; } for (FMazeAnimProxy::FClip& C : P.Clips) { C.Weight /= FMath::Max(N, .001f); }
}

bool FMazeAnimProxy::Evaluate(FPoseContext& Output)
{
	const int32 N = Clips.Num(); if (!N) { Output.ResetToRefPose(); return true; }
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	TArray<FCompactPose, TInlineAllocator<16>> Poses; TArray<FBlendedCurve, TInlineAllocator<16>> Curves; TArray<UE::Anim::FStackAttributeContainer, TInlineAllocator<16>> Attrs; TArray<float, TInlineAllocator<16>> Weights;
	Poses.SetNum(N); Curves.SetNum(N); Attrs.SetNum(N); Weights.SetNum(N);
	for (int32 I = 0; I < N; ++I)
	{
		Poses[I].SetBoneContainer(&Bones); Curves[I].InitFrom(Bones); Weights[I] = Clips[I].Weight;
		FAnimationPoseData Data(Poses[I], Curves[I], Attrs[I]); Clips[I].Seq->GetAnimationPose(Data, FAnimExtractContext(double(Clips[I].Time), false));
	}
	FAnimationPoseData Out(Output);
	if (N == 1) { Output.Pose.CopyBonesFrom(Poses[0]); Output.Curve.CopyFrom(Curves[0]); } else { FAnimationRuntime::BlendPosesTogether(Poses, Curves, Attrs, Weights, Out); }
	Output.Pose.NormalizeRotations();

	// Aim and wall handling, as turns about the body's own axes. The mesh faces -Y with +X on its right.
	auto Find = [&](const TCHAR* Name) { const int32 R = Bones.GetReferenceSkeleton().FindBoneIndex(Name); return R == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(R)); };
	auto Turn = [&](const TCHAR* Name, const FQuat& Q)
	{
		const FCompactPoseBoneIndex B = Find(Name); if (!B.IsValid()) { return; }
		FQuat G = FQuat::Identity; for (FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(B); P.IsValid(); P = Bones.GetParentBoneIndex(P)) { G = Output.Pose[P].GetRotation() * G; }
		FTransform& T = Output.Pose[B]; T.SetRotation((G.Inverse() * Q * G * T.GetRotation()).GetNormalized());
	};
	auto Yaw = [](float D) { return FQuat(FVector::UpVector, FMath::DegreesToRadians(D)); }; auto Up = [](float D) { return FQuat(FVector::ForwardVector, -FMath::DegreesToRadians(D)); };
	const float Pit = FMath::Clamp(M.Pitch, -75.f, 75.f);
	Turn(TEXT("root"), Yaw(M.Hips));
	Turn(TEXT("spine_01"), Yaw(M.Twist * .25f) * Up(Pit * .06f)); Turn(TEXT("spine_02"), Yaw(M.Twist * .30f) * Up(Pit * .10f)); Turn(TEXT("spine_03"), Yaw(M.Twist * .30f) * Up(Pit * .12f)); Turn(TEXT("neck_01"), Up(Pit * .22f)); Turn(TEXT("head"), Yaw(M.Twist * .15f) * Up(Pit * .32f));
	// Looking down at yourself: stand the back up straight, or a running lean puts the collar in front of the chest.
	if (const float Down = M.Inside * FMath::SmoothStep(18.f, 52.f, -Pit); Down > .01f)
	{
		auto At = [&](const TCHAR* Name) { FCompactPoseBoneIndex B = Find(Name); FTransform T = Output.Pose[B]; for (FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(B); P.IsValid(); P = Bones.GetParentBoneIndex(P)) { T = T * Output.Pose[P]; } return T.GetLocation(); };
		const FVector Back = At(TEXT("neck_01")) - At(TEXT("spine_01")); const float Leaning = FMath::RadiansToDegrees(FMath::Atan2(-Back.Y, Back.Z)), Fix = FMath::Max(Leaning - (M.bCrouch ? 24.f : 3.f), 0.f) * Down;
		Turn(TEXT("spine_01"), Up(Fix * .5f)); Turn(TEXT("spine_02"), Up(Fix * .5f * 1.15f)); Turn(TEXT("neck_01"), Up(-Fix * .5f));
	}
	// From the inside a run reads through the hands, so each forward swing comes up a little higher into view.
	const float Lift = M.Inside * (M.bGround && !M.bCrouch ? FMath::GetMappedRangeValueClamped(FVector2f(200.f, 720.f), FVector2f(0.f, 1.f), float(M.Vel.X)) : 0.f), Sw = FMath::Cos(2.f * PI * (M.Phase - .02f));
	const bool bShort = Hand.G.Long > 1.2f;	// she is shorter, so her hands swing closer to her face
	const float Stoop = M.Inside * FMath::SmoothStep(18.f, 52.f, -Pit);	// looking down brings the face over the hands, so they stay lower and wider
	if (Lift > .01f) { for (int32 S = 0; S < 2; ++S) { const float F = FMath::Square(.5f + .5f * (S ? Sw : -Sw)) * Lift * (1.f - .85f * Stoop); Turn(S ? TEXT("upperarm_l") : TEXT("upperarm_r"), Up((bShort ? 4.f : 36.f) * F)); Turn(S ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), Up(-8.f * F)); } }
	if (const float Wide = FMath::Max(Stoop * FMath::Clamp(float(M.Vel.Size()) / 300.f, .25f, 1.f), Lift * (bShort ? 1.f : .85f)); Wide > .01f) { for (int32 S = 0; S < 2; ++S) { const float Sd = S ? -1.f : 1.f; Turn(S ? TEXT("upperarm_l") : TEXT("upperarm_r"), FQuat(FVector::RightVector, FMath::DegreesToRadians(Sd * 19.f * Wide)) * Up((M.bCrouch ? -30.f : bShort ? -24.f : -12.f) * Stoop * Wide)); Turn(S ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), Yaw(Sd * 24.f * Wide)); } }
	auto Tuck = [&](const TCHAR* U, const TCHAR* L, float A, float S) { if (A > .01f) { Turn(U, FQuat(FVector::RightVector, FMath::DegreesToRadians(-S * 13.f * A))); Turn(L, Yaw(-S * 26.f * A)); } };
	Tuck(TEXT("upperarm_r"), TEXT("lowerarm_r"), M.TuckR * (1.f - M.Torch), 1.f); Tuck(TEXT("upperarm_l"), TEXT("lowerarm_l"), M.TuckL, -1.f);
	if (M.Torch > .01f)
	{
		const FCompactPoseBoneIndex U = Find(TEXT("upperarm_r")), L = Find(TEXT("lowerarm_r")), H = Find(TEXT("hand_r")); if (!U.IsValid() || !L.IsValid() || !H.IsValid()) { return true; }
		auto CS = [&](FCompactPoseBoneIndex B) { FTransform T = Output.Pose[B]; for (FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(B); P.IsValid(); P = Bones.GetParentBoneIndex(P)) { T = T * Output.Pose[P]; } return T; };
		const FTransform TU = CS(U), TL = CS(L), TH = CS(H), TP = CS(Bones.GetParentBoneIndex(U)); const FVector S0 = TU.GetLocation(), Look = M.Look.GetSafeNormal(); const float LA = FVector::Dist(TL.GetLocation(), S0), LB = FVector::Dist(TH.GetLocation(), TL.GetLocation());
		const FMazeGrip G = Hand.G;
		// Overhand, fist up beside the head: fingers wrap over the top, little finger towards the beam, elbow out to the side.
		FVector Away(-.22f, -.22f, 1.f); Away = (Away - Look * (Away | Look)).GetSafeNormal(); if (Away.IsNearlyZero()) { Away = FVector::UpVector; }
		const FQuat Turned = FRotationMatrix::MakeFromXY(Away, -Look).ToQuat() * FRotationMatrix::MakeFromXY(Hand.Out, Hand.Thumb).ToQuat().Inverse(); const FQuat HandQ = Turned * Hand.H;
		const FVector Wrist = M.Grip - Away * G.Out - Turned.RotateVector(Hand.Palm) * G.Palm; FVector Dir = Wrist - S0; const float D = FMath::Clamp(float(Dir.Size()), FMath::Abs(LA - LB) + 1.f, (LA + LB) * .985f); Dir.Normalize();
		FVector Pole(.70f, -.08f, -.78f); Pole = (Pole - Dir * (Pole | Dir)).GetSafeNormal(); const float X = (LA * LA + D * D - LB * LB) / (2.f * D), Y = FMath::Sqrt(FMath::Max(LA * LA - X * X, 0.f)); const FVector E = S0 + Dir * X + Pole * Y, W = S0 + Dir * D;
		const FQuat QU = FQuat::Slerp(TU.GetRotation(), FQuat::FindBetweenVectors(TL.GetLocation() - S0, E - S0) * TU.GetRotation(), M.Torch), QL = FQuat::Slerp(TL.GetRotation(), FQuat::FindBetweenVectors(TH.GetLocation() - TL.GetLocation(), W - E) * TL.GetRotation(), M.Torch), QH = FQuat::Slerp(TH.GetRotation(), HandQ, M.Torch);
		Output.Pose[U].SetRotation((TP.GetRotation().Inverse() * QU).GetNormalized()); Output.Pose[L].SetRotation((QU.Inverse() * QL).GetNormalized()); Output.Pose[H].SetRotation((QL.Inverse() * QH).GetNormalized());
		// Fingers close round the barrel.
		const float Way = (FQuat(Hand.Thumb, .5f).RotateVector(Hand.Out) | Hand.Palm) > 0.f ? 1.f : -1.f; auto Curl = [&](const FQuat& Q, float Deg) { return (Hand.H.Inverse() * FQuat(Hand.Thumb, Way * FMath::DegreesToRadians(Deg)) * Q).GetNormalized(); };
		const FQuat C1 = Curl(Hand.F1, G.F1), C2 = Curl(Hand.F2, G.F2);
		// The thumb goes round the other side of the barrel and closes on it.
		const FVector Reach = Hand.Out * G.TipOut + Hand.Thumb * G.TipAlong + Hand.Palm * G.TipPalm - Hand.ThBase; const FQuat CT = (Hand.H.Inverse() * FQuat::FindBetweenVectors(Hand.ThDir, Reach.GetSafeNormal()) * Hand.Th).GetNormalized(); const FCompactPoseBoneIndex F1 = Find(TEXT("fingers_01_r")), F2 = Find(TEXT("fingers_02_r")), Th = Find(TEXT("thumb_01_r"));
		if (F1.IsValid() && F2.IsValid()) { Output.Pose[F1].SetRotation(FQuat::Slerp(Output.Pose[F1].GetRotation(), C1, M.Torch).GetNormalized()); Output.Pose[F2].SetRotation(FQuat::Slerp(Output.Pose[F2].GetRotation(), (C1.Inverse() * C2).GetNormalized(), M.Torch).GetNormalized()); Output.Pose[F2].SetScale3D(FVector(FMath::Lerp(1.f, G.Short, M.Torch))); }
		if (Th.IsValid()) { Output.Pose[Th].SetScale3D(FVector(FMath::Lerp(1.f, G.Long, M.Torch))); Output.Pose[Th].SetRotation(FQuat::Slerp(Output.Pose[Th].GetRotation(), CT, M.Torch).GetNormalized()); }
	}
	return true;
}

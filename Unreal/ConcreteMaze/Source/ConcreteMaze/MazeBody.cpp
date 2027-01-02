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

const FMazeGrip FMazeGrip::Male = { 4.60f, 1.00f, -15.03f, 4.80f, { { { 14.2f, 74.2f, 30.9f }, { 30.4f, 76.1f, 33.1f }, { 38.8f, 62.6f, 31.4f }, { 43.3f, 38.2f, 21.4f } }, { 32.0f, 158.0f, 7.7f } }, { { { 103.0f, 107.0f, 79.0f }, { 100.0f, 99.0f, 66.0f }, { 96.0f, 87.0f, 69.0f }, { 92.0f, 76.0f, 75.0f } }, { 59.2f, 5.3f, 61.0f }, { { 1.3f, 0.3f, -0.07f }, { 0.0f, 0.0f, 0.0f }, { -4.7f, -1.2f, 0.24f }, { -5.4f, -1.4f, 0.27f } }, { -21.6f, 7.7f }, { 0.0f, 0.0f, -0.27f } } };
const FMazeGrip FMazeGrip::Female = { 1.57f, 1.57f, -19.82f, 5.41f, { { { 21.6f, 77.1f, 47.0f }, { 41.9f, 88.4f, 48.0f }, { 55.5f, 81.8f, 55.1f }, { 52.2f, 64.1f, 44.6f } }, { 21.4f, 54.0f, 70.0f } }, { { { 96.0f, 121.0f, 83.0f }, { 91.0f, 112.0f, 75.0f }, { 83.0f, 103.0f, 72.0f }, { 78.0f, 108.0f, 67.0f } }, { 67.4f, -8.5f, 59.5f }, { { 3.0f, 0.7f, -0.15f }, { 0.0f, 0.0f, 0.0f }, { -2.2f, -0.5f, 0.11f }, { -2.9f, -0.7f, 0.14f } }, { -25.4f, -18.2f }, { -0.83f, -0.52f, 0.7f } } };
const FMazeGrip FMazeGrip::Try[FMazeGrip::N] = { { 1.57f, 1.57f, -19.82f, 5.41f, { { { 21.6f, 77.1f, 47.0f }, { 41.9f, 88.4f, 48.0f }, { 55.5f, 81.8f, 55.1f }, { 52.2f, 64.1f, 44.6f } }, { 21.4f, 54.0f, 70.0f } }, { { { 96.0f, 121.0f, 83.0f }, { 91.0f, 112.0f, 75.0f }, { 83.0f, 103.0f, 72.0f }, { 78.0f, 108.0f, 67.0f } }, { 67.4f, -8.5f, 59.5f }, { { 3.0f, 0.7f, -0.15f }, { 0.0f, 0.0f, 0.0f }, { -2.2f, -0.5f, 0.11f }, { -2.9f, -0.7f, 0.14f } }, { -25.4f, -18.2f }, { -0.83f, -0.52f, 0.7f } } } };
const FMazeGrip* FMazeGrip::Force = nullptr;
const FMazeWrap FMazeWrap::Male[FMazeWrap::N] = { { 0.9f, 4.15f, 0.57f, { { { 21.3f, 89.3f, 36.0f }, { 46.1f, 88.9f, 41.1f }, { 55.7f, 74.5f, 42.0f }, { 56.4f, 53.4f, 32.0f } }, { 17.5f, 29.6f, 63.6f }, {}, { 32.8f, 23.0f } } }, { 1.5f, 4.15f, 1.27f, { { { 19.0f, 72.0f, 31.1f }, { 40.7f, 66.8f, 35.8f }, { 46.9f, 54.6f, 31.0f }, { 48.8f, 31.0f, 18.8f } }, { 31.6f, -10.1f, 60.6f }, {}, { 28.9f, 18.6f } } }, { 2.3f, 4.35f, 2.07f, { { { 14.3f, 51.2f, 25.1f }, { 30.7f, 49.1f, 27.4f }, { 38.1f, 36.4f, 22.0f }, { 39.8f, 14.1f, 8.8f } }, { 49.1f, -27.3f, 51.3f }, {}, { 28.5f, 15.2f } } }, { 3.5f, 5.15f, 3.05f, { { { 5.7f, 30.6f, 15.2f }, { 16.5f, 31.8f, 16.0f }, { 20.5f, 24.3f, 11.9f }, { 15.6f, 17.7f, 7.1f } }, { 54.4f, -69.2f, 59.0f }, {}, { 31.0f, -18.1f } } }, { 5.0f, 5.55f, 4.54f, { { { 3.4f, 17.7f, 7.4f }, { 11.3f, 19.2f, 7.8f }, { 14.0f, 13.2f, 4.3f }, { 9.7f, 10.1f, 1.7f } }, { 58.5f, -176.0f, 61.7f }, {}, { 5.0f, 14.2f } } }, { 9.0f, 4.45f, 9.93f, { { { 18.2f, 2.2f, -1.9f }, { 23.2f, 1.5f, -2.2f }, { 23.3f, 0.0f, -3.8f }, { 21.3f, 1.3f, -2.5f } }, { 52.7f, 157.0f, 58.0f }, {}, { -26.2f, 16.1f } } } };
const FMazeWrap FMazeWrap::Female[FMazeWrap::N] = { { 0.9f, 1.56f, 1.87f, { { { 35.6f, 81.0f, 49.1f }, { 55.7f, 93.6f, 54.3f }, { 58.6f, 90.6f, 54.4f }, { 49.4f, 76.6f, 46.5f } }, { 51.4f, -17.9f, 57.9f }, {}, { 25.6f, 15.5f } } }, { 1.5f, 2.26f, 2.26f, { { { 18.2f, 59.6f, 36.6f }, { 35.5f, 74.1f, 45.4f }, { 38.8f, 71.9f, 43.2f }, { 31.8f, 57.7f, 34.8f } }, { 52.2f, -21.5f, 38.3f }, {}, { 19.0f, 14.4f } } }, { 2.3f, 2.56f, 3.02f, { { { 15.7f, 34.4f, 21.7f }, { 26.8f, 52.2f, 32.7f }, { 29.0f, 51.1f, 30.6f }, { 23.6f, 38.3f, 23.3f } }, { 53.0f, -40.7f, 33.5f }, {}, { 8.2f, 11.1f } } }, { 3.5f, 2.56f, 4.32f, { { { 15.0f, 21.7f, 11.6f }, { 25.2f, 28.4f, 13.8f }, { 26.4f, 29.1f, 13.8f }, { 19.2f, 25.2f, 12.4f } }, { 53.0f, -71.1f, 40.5f }, {}, { 9.4f, -10.6f } } }, { 5.0f, 2.96f, 5.78f, { { { 11.5f, 13.2f, 5.2f }, { 19.0f, 17.8f, 7.3f }, { 19.5f, 18.5f, 7.3f }, { 12.9f, 16.9f, 6.3f } }, { 52.2f, -81.9f, 41.6f }, {}, { 2.2f, -6.1f } } }, { 9.0f, 1.86f, 10.2f, { { { 17.0f, 6.3f, -0.6f }, { 21.8f, 7.3f, -0.3f }, { 21.9f, 7.7f, -0.3f }, { 16.5f, 8.6f, -0.3f } }, { 55.3f, -104.6f, 40.6f }, {}, { -4.4f, -15.5f } } } };
FVector FMazeHand::Around(float Thick, FQuat* To) const
{
	int32 K = 0; while (K < FMazeWrap::N - 2 && Thick > WrapAt[K + 1][0]) { ++K; } const float T = FMath::Clamp((Thick - WrapAt[K][0]) / FMath::Max(WrapAt[K + 1][0] - WrapAt[K][0], .01f), 0.f, 1.f);
	if (To) { for (int32 J = 0; J < Joints; ++J) { To[J] = FQuat::Slerp(Wrap[K][J], Wrap[K + 1][J], T); } } return Out * FMath::Lerp(WrapAt[K][1], WrapAt[K + 1][1], T) + Palm * FMath::Lerp(WrapAt[K][2], WrapAt[K + 1][2], T);
}
static const TCHAR* JointName[2][FMazeHand::Joints] = {
	{ TEXT("f_index_01_r"), TEXT("f_index_02_r"), TEXT("f_index_03_r"), TEXT("f_middle_01_r"), TEXT("f_middle_02_r"), TEXT("f_middle_03_r"), TEXT("f_ring_01_r"), TEXT("f_ring_02_r"), TEXT("f_ring_03_r"), TEXT("f_pinky_01_r"), TEXT("f_pinky_02_r"), TEXT("f_pinky_03_r"), TEXT("thumb_01_r"), TEXT("thumb_02_r") },
	{ TEXT("f_index_01_l"), TEXT("f_index_02_l"), TEXT("f_index_03_l"), TEXT("f_middle_01_l"), TEXT("f_middle_02_l"), TEXT("f_middle_03_l"), TEXT("f_ring_01_l"), TEXT("f_ring_02_l"), TEXT("f_ring_03_l"), TEXT("f_pinky_01_l"), TEXT("f_pinky_02_l"), TEXT("f_pinky_03_l"), TEXT("thumb_01_l"), TEXT("thumb_02_l") } };
static const FMazeFingers LooseHand = { { { 22.f, 26.f, 14.f }, { 26.f, 30.f, 16.f }, { 30.f, 32.f, 18.f }, { 32.f, 32.f, 18.f } }, { 12.f, 100.f, 12.f } };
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
	const FMazeGrip& G = Hand.G;
	auto Measure = [&](FMazeHand& A, bool bLeft)
	{
		const float Sd = bLeft ? -1.f : 1.f; const FTransform H = Ref(bLeft ? TEXT("hand_l") : TEXT("hand_r")); A.L = Ref(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r")).GetRotation(); A.H = H.GetRotation();
		A.Out = (Ref(bLeft ? TEXT("fingers_01_l") : TEXT("fingers_01_r")).GetLocation() - H.GetLocation()).GetSafeNormal(); A.Thumb = (FVector(0.f, -1.f, 0.f) - A.Out * -A.Out.Y).GetSafeNormal(); A.Palm = FVector::CrossProduct(A.Out, A.Thumb).GetSafeNormal(); if (A.Palm.X * Sd > 0.f) { A.Palm = -A.Palm; }
		A.Barrel = FQuat(A.Palm, FMath::DegreesToRadians(G.Tilt)).RotateVector(A.Thumb);
		FTransform J[FMazeHand::Joints]; for (int32 I = 0; I < FMazeHand::Joints; ++I) { J[I] = Ref(JointName[bLeft][I]); }
		const float Way = (FQuat(A.Thumb, .5f).RotateVector(A.Out) | A.Palm) > 0.f ? 1.f : -1.f;
		const FVector TD = (J[13].GetLocation() - J[12].GetLocation()).GetSafeNormal(), E1 = (A.Palm - TD * (A.Palm | TD)).GetSafeNormal(), E2 = FVector::CrossProduct(TD, E1) * Sd, TA = FVector::CrossProduct(TD, A.Out * .2f - A.Thumb * .75f + A.Palm * .75f).GetSafeNormal();
		auto Shift = [&H](float* V, const FVector& By) { const FVector X = H.InverseTransformVector(By); V[0] = float(X.X); V[1] = float(X.Y); V[2] = float(X.Z); };
		// Turns a table of bends into local rotations. Off tips the thumb away from the end of the barrel.
		auto Make = [&](const FMazeFingers& Fi, FQuat* To, float Off, float (*At)[3] = nullptr)
		{
			for (int32 K1 = 0; K1 < 4; ++K1)
			{
				const FVector D = (J[K1 * 3 + 1].GetLocation() - J[K1 * 3].GetLocation()).GetSafeNormal(), Ax = (A.Thumb - D * (A.Thumb | D)).GetSafeNormal(); FQuat Up = A.H; float Sum = 0.f;
				const FQuat Shut = FQuat(A.Out, Sd * FMath::DegreesToRadians(Fi.S[K1][0])) * FQuat(A.Palm, Sd * FMath::DegreesToRadians(Fi.S[K1][1])); if (At) { Shift(At[K1 * 3], A.Thumb * Fi.S[K1][2]); }
				for (int32 I = 0; I < 3; ++I) { Sum += Fi.F[K1][I]; const FQuat Q = Shut * FQuat(Ax, Way * FMath::DegreesToRadians(Sum)) * J[K1 * 3 + I].GetRotation(); To[K1 * 3 + I] = (Up.Inverse() * Q).GetNormalized(); Up = Q; }
			}
			const float Le = FMath::DegreesToRadians(Fi.T[0]), Ro = FMath::DegreesToRadians(Fi.T[1]); const FVector D = (TD * FMath::Cos(Le) + (E1 * FMath::Cos(Ro) + E2 * FMath::Sin(Ro)) * FMath::Sin(Le)).GetSafeNormal();
			const FQuat Tip(FVector::CrossProduct(D, A.Barrel).GetSafeNormal(), FMath::DegreesToRadians(Off)), QA = Tip * FQuat(D, Sd * FMath::DegreesToRadians(Fi.Roll[0])) * FQuat::FindBetweenVectors(TD, D), Q1 = QA * J[12].GetRotation(), Q2 = QA * FQuat(TD, Sd * FMath::DegreesToRadians(Fi.Roll[1])) * FQuat(TA, FMath::DegreesToRadians(Fi.T[2])) * J[13].GetRotation(); To[12] = (A.H.Inverse() * Q1).GetNormalized(); To[13] = (Q1.Inverse() * Q2).GetNormalized(); if (At) { Shift(At[12], A.Out * Fi.Base[0] + A.Thumb * Fi.Base[1] + A.Palm * Fi.Base[2]); }
		};
		Make(G.Fist, A.Fist, 0.f, A.FistAt); Make(LooseHand, A.Loose, 0.f); Make(G.Hold, A.Hold, 0.f); Make(G.Hold, A.Lift, 17.f); Make(G.Hold, A.Press, -5.f);
		const FMazeWrap* W0 = bF ? FMazeWrap::Female : FMazeWrap::Male; for (int32 K1 = 0; K1 < FMazeWrap::N; ++K1) { Make(W0[K1].Fingers, A.Wrap[K1], 0.f); A.WrapAt[K1][0] = W0[K1].Thick; A.WrapAt[K1][1] = W0[K1].Out; A.WrapAt[K1][2] = W0[K1].Palm; }
	};
	Measure(Hand, false); Measure(HandL, true);
	const FTransform H = Ref(TEXT("hand_r")), T0(FRotationMatrix::MakeFromYZ(-Hand.Barrel, -Hand.Palm).ToQuat(), H.GetLocation() + Hand.Out * G.Out + Hand.Palm * G.Palm - Hand.Barrel * G.Back, FVector(.8f)); Hand.Torch = T0.GetRelativeTransform(H);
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

	FMazeAnimProxy& P = GetProxyOnGameThread<FMazeAnimProxy>(); P.M = M; P.Hand = Hand; P.HandL = HandL; P.Run = Ground * (1.f - CrouchA) * FMath::SmoothStep(180.f, 420.f, float(M.Vel.X)); P.Fast = FMath::SmoothStep(430.f, 720.f, float(M.Vel.X)); P.Clips.Reset();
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
	if (const float Tw = M.ItemTwist * M.Item * FMath::Lerp(1.f, .45f, M.Inside); FMath::Abs(Tw) > .05f) { Turn(TEXT("spine_01"), Yaw(Tw * .25f)); Turn(TEXT("spine_02"), Yaw(Tw * .35f)); Turn(TEXT("spine_03"), Yaw(Tw * .4f)); }	// a swing comes from the waist
	// Looking down at yourself: stand the back up straight, or a running lean puts the collar in front of the chest.
	if (const float Down = M.Inside * FMath::SmoothStep(18.f, 52.f, -Pit); Down > .01f)
	{
		auto At = [&](const TCHAR* Name) { FCompactPoseBoneIndex B = Find(Name); FTransform T = Output.Pose[B]; for (FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(B); P.IsValid(); P = Bones.GetParentBoneIndex(P)) { T = T * Output.Pose[P]; } return T.GetLocation(); };
		const FVector Back = At(TEXT("neck_01")) - At(TEXT("spine_01")); const float Leaning = FMath::RadiansToDegrees(FMath::Atan2(-Back.Y, Back.Z)), Fix = FMath::Max(Leaning - (M.bCrouch ? 24.f : 3.f), 0.f) * Down;
		Turn(TEXT("spine_01"), Up(Fix * .5f)); Turn(TEXT("spine_02"), Up(Fix * .5f * 1.15f)); Turn(TEXT("neck_01"), Up(-Fix * .5f));
	}
	auto CS = [&](FCompactPoseBoneIndex B) { FTransform T = Output.Pose[B]; for (FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(B); P.IsValid(); P = Bones.GetParentBoneIndex(P)) { T = T * Output.Pose[P]; } return T; };
	// Part of the hand's roll is taken by the forearm, so the wrist never wrings.
	auto Roll = [](const FMazeHand& A, const FQuat& QL, const FQuat& QH, const FVector& Fwd, float Part) { const FVector X = FVector::VectorPlaneProject((QL * A.L.Inverse()).RotateVector(A.Palm), Fwd), Y = FVector::VectorPlaneProject((QH * A.H.Inverse()).RotateVector(A.Palm), Fwd); return FQuat(Fwd, FMath::Atan2(float(FVector::CrossProduct(X, Y) | Fwd), float(X | Y)) * Part) * QL; };
	const float Stoop = M.Inside * FMath::SmoothStep(18.f, 52.f, -Pit);	// looking down brings the face over the hands, so they stay lower and wider
	if (const float Wide = Stoop * FMath::Clamp(float(M.Vel.Size()) / 300.f, .25f, 1.f); Wide > .01f) { for (int32 S = 0; S < 2; ++S) { const float Sd = S ? -1.f : 1.f; Turn(S ? TEXT("upperarm_l") : TEXT("upperarm_r"), FQuat(FVector::RightVector, FMath::DegreesToRadians(Sd * 19.f * Wide)) * Up((M.bCrouch ? -30.f : -12.f) * Stoop * Wide)); Turn(S ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), Yaw(Sd * 24.f * Wide)); } }
	// Running arms: the whole arm pumps from the shoulder with the elbow held bent and the fist closed, forward with the opposite leg.
	// From the inside the same swing rides higher, so each fist comes up into view in turn.
	if (Run > .01f)
	{
		const float In = M.Inside * (1.f - .85f * Stoop);
		for (int32 S = 0; S < 2; ++S)
		{
			const bool bL = S == 1; const FMazeHand& A = bL ? HandL : Hand; const float Sd = bL ? -1.f : 1.f, Ph = M.Phase - .02f - (bL ? 0.f : .5f);
			const FCompactPoseBoneIndex U = Find(bL ? TEXT("upperarm_l") : TEXT("upperarm_r")), L = Find(bL ? TEXT("lowerarm_l") : TEXT("lowerarm_r")), H = Find(bL ? TEXT("hand_l") : TEXT("hand_r")); if (!U.IsValid() || !L.IsValid() || !H.IsValid()) { continue; }
			// Each value runs from the back of the swing to the front: seen from outside, then from inside.
			auto Key = [&](float Lag, float Back, float Front, float InBack, float InFront) { const float K = FMath::Pow(.5f + .5f * FMath::Cos(2.f * PI * (Ph - Lag)), 1.f - .35f * In); return FMath::DegreesToRadians(FMath::Lerp(FMath::Lerp(Back, InBack, In), FMath::Lerp(Front, InFront, In), K)); };
			const float Sw = Key(0.f, FMath::Lerp(-34.f, -52.f, Fast), FMath::Lerp(30.f, 44.f, Fast), FMath::Lerp(14.f, 8.f, Fast), FMath::Lerp(80.f, 100.f, Fast)), El = Sw + Key(.05f, FMath::Lerp(78.f, 72.f, Fast), FMath::Lerp(98.f, 108.f, Fast), 96.f, FMath::Lerp(70.f, 60.f, Fast)), Ab = Key(0.f, 20.f, 10.f, 20.f, 14.f), In2 = Key(0.f, 4.f, 24.f, 8.f, 28.f);
			const FVector DU(Sd * FMath::Sin(Ab), -FMath::Sin(Sw) * FMath::Cos(Ab), -FMath::Cos(Sw) * FMath::Cos(Ab)), DL(-Sd * FMath::Sin(In2), -FMath::Sin(El) * FMath::Cos(In2), -FMath::Cos(El) * FMath::Cos(In2)), Face(-Sd, .45f * In, -.25f);	// palms in, and a little towards the eyes from inside, so the backs of the hands always face away
			const FTransform TU = CS(U), TL = CS(L), TH = CS(H); const FQuat TP = CS(Bones.GetParentBoneIndex(U)).GetRotation(), HandQ = FRotationMatrix::MakeFromXY(DL, Face).ToQuat() * FRotationMatrix::MakeFromXY(A.Out, A.Palm).ToQuat().Inverse() * A.H;
			const FQuat ToL = Roll(A, FQuat::FindBetweenVectors(TH.GetLocation() - TL.GetLocation(), DL) * TL.GetRotation(), HandQ, DL, .6f);
			const FQuat QU = FQuat::Slerp(TU.GetRotation(), FQuat::FindBetweenVectors(TL.GetLocation() - TU.GetLocation(), DU) * TU.GetRotation(), Run), QL = FQuat::Slerp(TL.GetRotation(), ToL, Run), QH = FQuat::Slerp(TH.GetRotation(), HandQ, Run);
			Output.Pose[U].SetRotation((TP.Inverse() * QU).GetNormalized()); Output.Pose[L].SetRotation((QU.Inverse() * QL).GetNormalized()); Output.Pose[H].SetRotation((QL.Inverse() * QH).GetNormalized());
		}
	}
	auto Tuck = [&](const TCHAR* U, const TCHAR* L, float A, float S) { if (A > .01f) { Turn(U, FQuat(FVector::RightVector, FMath::DegreesToRadians(-S * 13.f * A))); Turn(L, Yaw(-S * 26.f * A)); } };
	Tuck(TEXT("upperarm_r"), TEXT("lowerarm_r"), M.TuckR * (1.f - M.Torch), 1.f); Tuck(TEXT("upperarm_l"), TEXT("lowerarm_l"), M.TuckL, -1.f);
	// Hands hang loose, and close into fists on the run. With the light out the right hand holds it.
	for (int32 S = 0; S < 2; ++S)
	{
		const FMazeHand& A = S ? HandL : Hand; const float Tight = Run; const bool bFirst = (S == 1) == M.bItemLeft; const float Full = bFirst ? FMath::Clamp(M.Item, 0.f, 1.f) : FMath::Clamp(M.Item * M.Item2, 0.f, 1.f); FQuat Round[FMazeHand::Joints]; if (Full > .01f) { A.Around(bFirst ? M.ItemThick : M.Item2Thick, Round); }
		for (int32 I = 0; I < FMazeHand::Joints; ++I)
		{
			const FCompactPoseBoneIndex B = Find(JointName[S][I]); if (!B.IsValid()) { continue; }
			FQuat Q = FQuat::Slerp(A.Loose[I], A.Fist[I], Tight); if (Full > .01f) { Q = FQuat::Slerp(Q, Round[I], Full); } if (!S && M.Torch > .01f) { Q = FQuat::Slerp(Q, FQuat::Slerp(A.Hold[I], M.Button > 0.f ? A.Lift[I] : A.Press[I], FMath::Min(FMath::Abs(M.Button), 1.f)), M.Torch); } Output.Pose[B].SetRotation(Q.GetNormalized());
			const float Free = Tight * (1.f - Full) * (S ? 1.f : 1.f - FMath::Clamp(M.Torch, 0.f, 1.f)); if (Free > .001f) { Output.Pose[B].AddToTranslation(FVector(A.FistAt[I][0], A.FistAt[I][1], A.FistAt[I][2]) * Free); }	// knuckles close up, thumb comes across
		}
	}
	if (M.Item > .01f)
	{
		// Anything else that is held: each fist goes where it is told, thumb and knuckles pointing where they are told, and the elbow follows.
		struct FArm { FCompactPoseBoneIndex U, L, H; }; auto ArmOf = [&](bool bL) { return FArm{ Find(bL ? TEXT("upperarm_l") : TEXT("upperarm_r")), Find(bL ? TEXT("lowerarm_l") : TEXT("lowerarm_r")), Find(bL ? TEXT("hand_l") : TEXT("hand_r")) }; };
		auto Facing = [&](bool bL, const FVector& Up0, const FVector& Fwd0) { const FMazeHand& A = bL ? HandL : Hand; return FRotationMatrix::MakeFromXY(Up0, Fwd0).ToQuat() * FRotationMatrix::MakeFromXY(A.Barrel, A.Out).ToQuat().Inverse(); };
		const bool bL1 = M.bItemLeft; const FArm Arm1 = ArmOf(bL1), Arm2 = ArmOf(!bL1); if (!Arm1.U.IsValid() || !Arm1.L.IsValid() || !Arm1.H.IsValid() || !Arm2.U.IsValid() || !Arm2.L.IsValid() || !Arm2.H.IsValid()) { return true; }
		// Bring the whole thing nearer until both hands can reach it.
		FVector Pull = FVector::ZeroVector; for (int32 It = 0; It < 4; ++It)
		{
			for (int32 K = 0; K < 2; ++K)
			{
				if (K && (!M.bItemBoth || M.Item2 < .5f)) { continue; } const bool bL = K ? !bL1 : bL1; const FArm& R = K ? Arm2 : Arm1; const FMazeHand& A = bL ? HandL : Hand; const FVector S0 = CS(R.U).GetLocation(), E0 = CS(R.L).GetLocation(), W0 = CS(R.H).GetLocation();
				const float Most = (FVector::Dist(S0, E0) + FVector::Dist(E0, W0)) * .965f; const FVector V = (K ? M.Item2Grip : M.ItemGrip) + Pull - Facing(bL, K ? M.Item2Up : M.ItemUp, K ? M.Item2Fwd : M.ItemFwd).RotateVector(A.Around(K ? M.Item2Thick : M.ItemThick)) - S0; const float D = V.Size(); if (D > Most) { Pull -= V / D * (D - Most); }
			}
		}
		auto Reach = [&](bool bL, const FArm& R, const FVector& Grip, const FVector& Up0, const FVector& Fwd0, float Thick, float Much)
		{
			const FMazeHand& A = bL ? HandL : Hand; const float Sd = bL ? -1.f : 1.f, Up1 = FMath::Min(Much * 1.4f, 1.f); const FCompactPoseBoneIndex U = R.U, L = R.L, H = R.H;
			const FTransform TU = CS(U), TL = CS(L), TH = CS(H), TP = CS(Bones.GetParentBoneIndex(U)); const FVector S0 = TU.GetLocation(); const float LA = FVector::Dist(TL.GetLocation(), S0), LB = FVector::Dist(TH.GetLocation(), TL.GetLocation());
			const FQuat Turned = Facing(bL, Up0, Fwd0); FVector Dir = Grip - Turned.RotateVector(A.Around(Thick)) - S0; const float D = FMath::Clamp(float(Dir.Size()), FMath::Abs(LA - LB) + 1.f, (LA + LB) * .985f); Dir.Normalize();
			FVector Pole(.50f * Sd, .30f, -.95f); Pole = (Pole - Dir * (Pole | Dir)).GetSafeNormal(); const float X = (LA * LA + D * D - LB * LB) / (2.f * D), Y = FMath::Sqrt(FMath::Max(LA * LA - X * X, 0.f)); const FVector E = S0 + Dir * X + Pole * Y, W = S0 + Dir * D, Fwd = (W - E).GetSafeNormal();
			const FQuat HandQ = Turned * A.H, ToL = Roll(A, FQuat::FindBetweenVectors(TH.GetLocation() - TL.GetLocation(), W - E) * TL.GetRotation(), HandQ, Fwd, .5f);
			const FQuat QU = FQuat::Slerp(TU.GetRotation(), FQuat::FindBetweenVectors(TL.GetLocation() - S0, E - S0) * TU.GetRotation(), Up1), QL = FQuat::Slerp(TL.GetRotation(), ToL, Up1), QH = FQuat::Slerp(TH.GetRotation(), HandQ, Up1);
			Output.Pose[U].SetRotation((TP.GetRotation().Inverse() * QU).GetNormalized()); Output.Pose[L].SetRotation((QU.Inverse() * QL).GetNormalized()); Output.Pose[H].SetRotation((QL.Inverse() * QH).GetNormalized());
		};
		Reach(bL1, Arm1, M.ItemGrip + Pull, M.ItemUp, M.ItemFwd, M.ItemThick, M.Item); if (M.Item2 > .01f) { Reach(!bL1, Arm2, M.Item2Grip + (M.bItemBoth ? Pull : FVector::ZeroVector), M.Item2Up, M.Item2Fwd, M.Item2Thick, M.Item * M.Item2); }
	}
	if (M.Torch > .01f)
	{
		const FCompactPoseBoneIndex U = Find(TEXT("upperarm_r")), L = Find(TEXT("lowerarm_r")), H = Find(TEXT("hand_r")); if (!U.IsValid() || !L.IsValid() || !H.IsValid()) { return true; }
		const FTransform TU = CS(U), TL = CS(L), TH = CS(H), TP = CS(Bones.GetParentBoneIndex(U)); const FVector S0 = TU.GetLocation(), Look = M.Look.GetSafeNormal(); const float LA = FVector::Dist(TL.GetLocation(), S0), LB = FVector::Dist(TH.GetLocation(), TL.GetLocation());
		const FMazeGrip& G = Hand.G;
		// Overhand, fist up beside the head: fingers wrap over the top, little finger towards the beam. The hand carries straight on from the forearm, so solve the two together.
		const FQuat Rest = FRotationMatrix::MakeFromXY(Hand.Barrel, Hand.Out).ToQuat().Inverse(); FVector Away(-.35f, -.1f, 1.f), E = S0, W = S0; FQuat Turned = FQuat::Identity;
		for (int32 It = 0; It < 5; ++It)
		{
			Turned = FRotationMatrix::MakeFromXY(-Look, Away).ToQuat() * Rest; FVector Dir = M.Grip - Turned.RotateVector(Hand.Out * G.Out + Hand.Palm * G.Palm) - S0; const float D = FMath::Clamp(float(Dir.Size()), FMath::Abs(LA - LB) + 1.f, (LA + LB) * .985f); Dir.Normalize();
			FVector Pole(.55f, .25f, -.95f); Pole = (Pole - Dir * (Pole | Dir)).GetSafeNormal(); const float X = (LA * LA + D * D - LB * LB) / (2.f * D), Y = FMath::Sqrt(FMath::Max(LA * LA - X * X, 0.f)); E = S0 + Dir * X + Pole * Y; W = S0 + Dir * D; Away = (W - E).GetSafeNormal();
		}
		const FQuat HandQ = Turned * Hand.H, ToL = Roll(Hand, FQuat::FindBetweenVectors(TH.GetLocation() - TL.GetLocation(), W - E) * TL.GetRotation(), HandQ, Away, .5f);
		const FQuat QU = FQuat::Slerp(TU.GetRotation(), FQuat::FindBetweenVectors(TL.GetLocation() - S0, E - S0) * TU.GetRotation(), M.Torch), QL = FQuat::Slerp(TL.GetRotation(), ToL, M.Torch), QH = FQuat::Slerp(TH.GetRotation(), HandQ, M.Torch);
		Output.Pose[U].SetRotation((TP.GetRotation().Inverse() * QU).GetNormalized()); Output.Pose[L].SetRotation((QU.Inverse() * QL).GetNormalized()); Output.Pose[H].SetRotation((QL.Inverse() * QH).GetNormalized());
	}
	return true;
}

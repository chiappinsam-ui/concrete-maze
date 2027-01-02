# Kept for reference: made in a cloud workspace, so its paths need changing before it runs here. MazeCarry.cpp is what the game uses.
import json,numpy as np,carry,hashlib
S='/mnt/user-data/uploads/ConcreteMaze/Unreal/ConcreteMaze/Source/ConcreteMaze/'; O='/mnt/user-data/outputs/carry_new/'
import os; os.makedirs(O,exist_ok=True); T,K,IT=carry.T,carry.K,carry.IT
def f(x):
    s='%.3f'%(float(x)+0.0); s=s.rstrip('0'); s+='0' if s.endswith('.') else ''; return ('0.0' if s=='-0.0' else s)+'f'
v=lambda a:'{ '+', '.join(f(x) for x in a)+' }'
U=list(K); z=np.zeros(3)
h='''#pragma once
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
enum EMazeUse : uint8 { '''+', '.join('Use_'+u for u in U)+''', Use_Count };
CONCRETEMAZE_API const FMazeCarry& MazeCarry(EMazeItem I);
/** Where the motion is at S from 0 to 1: forward right up, over the top, to the right, head to the right, slide along the shaft, other hand on, its own forward right up, turn of the chest. */
CONCRETEMAZE_API void MazeMove(uint8 Use, float S, float (&To)[12]);
'''
c='// Made by scripts/h12_carry.py.\n#include "MazeCarry.h"\nstatic const FMazeCarry Carries[] = {\n\t{},\n'
for n in IT:
    q=T[n]; g=lambda k,d=z:q.get(k,d)
    c+='\t{ '+', '.join([f(q['k']),v(q['P1']),v(q['Z1']),v(q['X1']),f(q['r1']),v(g('P2')),v(g('Z2')),v(g('X2')),f(g('r2',1.5)),v(q['V']),v(q['U']),v(q['F']),v(g('V2')),v(g('U2')),v(g('F2')),str(q['two']),'true' if q.get('free') else 'false','true' if q.get('off') else 'false','true' if n=='GrapeBunch' else 'false','Use_'+q['use'],f(q['L'])])+' },\t// '+n+'\n'
c+='};\nstatic_assert(UE_ARRAY_COUNT(Carries) == int32(EMazeItem::Count), "one row for each item");\nconst FMazeCarry& MazeCarry(EMazeItem I) { return Carries[FMath::Clamp(int32(I), 0, int32(EMazeItem::Count) - 1)]; }\n\n'
for u in U: c+='static const float Move_%s[][13] = { '%u+', '.join(v(r) for r in K[u])+' };\n'
c+='''static const struct { const float (*Key)[13]; int32 Num; } Moves[] = { '''+', '.join('{ Move_%s, UE_ARRAY_COUNT(Move_%s) }'%(u,u) for u in U)+''' };
static_assert(UE_ARRAY_COUNT(Moves) == int32(Use_Count), "one motion for each use");
void MazeMove(uint8 Use, float S, float (&To)[12])
{
	const float (*Key)[13] = Moves[FMath::Min(int32(Use), int32(Use_Count) - 1)].Key; const int32 N = Moves[FMath::Min(int32(Use), int32(Use_Count) - 1)].Num; if (S <= 0.f || S >= 1.f) { for (int32 I = 0; I < 12; ++I) { To[I] = Key[0][I + 1]; } return; }
	int32 K = 0; while (K < N - 2 && S > Key[K + 1][0]) { ++K; } const float H = Key[K + 1][0] - Key[K][0], U = (S - Key[K][0]) / H, U2 = U * U, U3 = U2 * U;
	// Flows through the keys without ever overshooting one.
	auto Slope = [Key, N](int32 J, int32 I) { if (J <= 0 || J >= N - 1) { return 0.f; } const float A = (Key[J][I] - Key[J - 1][I]) / (Key[J][0] - Key[J - 1][0]), B = (Key[J + 1][I] - Key[J][I]) / (Key[J + 1][0] - Key[J][0]); return A * B > 0.f ? 2.f * A * B / (A + B) : 0.f; };
	for (int32 I = 1; I < 13; ++I) { To[I - 1] = (2.f * U3 - 3.f * U2 + 1.f) * Key[K][I] + (U3 - 2.f * U2 + U) * H * Slope(K, I) + (3.f * U2 - 2.f * U3) * Key[K + 1][I] + (U3 - U2) * H * Slope(K + 1, I); }
}
'''
open(O+'MazeCarry.h','w').write(h); open(O+'MazeCarry.cpp','w').write(c)
def rep(s,a,b,n=1): assert s.count(a)==n,(s.count(a),a[:100]); return s.replace(a,b)
rd=lambda n:open(S+n,encoding='utf8',newline='').read(); out={}
# ---------------- body
s=rd('MazeBody.h')
i=s.index('	float Item = 0.f, ItemFat = 0.f;'); j=s.index('\n',i)
s=s[:i]+'''	// Something in the hand, see AMazeHands: how far it is up, how thick it is, which hand, where the fist goes, which way the thumb and the knuckles point. Then the same for the other hand.
	float Item = 0.f, ItemThick = 1.5f; bool bItemLeft = false, bItemBoth = false; FVector ItemGrip = FVector::ZeroVector, ItemUp = FVector::UpVector, ItemFwd = FVector(0.f, -1.f, 0.f);
	float Item2 = 0.f, Item2Thick = 1.5f, ItemTwist = 0.f; FVector Item2Grip = FVector::ZeroVector, Item2Up = FVector::UpVector, Item2Fwd = FVector(0.f, -1.f, 0.f);'''+s[j:]
s=rep(s,'/** A hand as modelled:','''/** A hand closed round something, by how thick it is: where the middle of it is from the wrist (along the hand, towards the palm) and the fingers. Fitted to both hand meshes in scripts/h12_grips.py. */
struct FMazeWrap { float Thick, Out, Palm; FMazeFingers Fingers; static const int32 N = 6; static const FMazeWrap Male[N], Female[N]; };
/** A hand as modelled:''')
s=rep(s,'FTransform Torch; FMazeGrip G = FMazeGrip::Male; };','FTransform Torch; FMazeGrip G = FMazeGrip::Male;\n\tFQuat Wrap[FMazeWrap::N][Joints]; float WrapAt[FMazeWrap::N][3] = {};	// thickness, along the hand, towards the palm\n\t/** The fingers for something this thick, and where its middle goes. */\n\tFVector Around(float Thick, FQuat* To = nullptr) const; };')
out['MazeBody.h']=s
s=rd('MazeBody.cpp'); G={w:json.load(open(f'grips_{w}.json')) for w in('male','female')}
wr=''
for w in G: wr+='const FMazeWrap FMazeWrap::%s[FMazeWrap::N] = { '%w.capitalize()+', '.join('{ %s, %s, %s, { { %s }, %s, {}, { %s, %s } } }'%(f(q['r']),f(q['o']),f(q['p']),', '.join(v(x) for x in q['F']),v(q['T'][:3]),f(q['T'][3]),f(q['T'][4])) for q in G[w])+' };\n'
wr+='''FVector FMazeHand::Around(float Thick, FQuat* To) const
{
	int32 K = 0; while (K < FMazeWrap::N - 2 && Thick > WrapAt[K + 1][0]) { ++K; } const float T = FMath::Clamp((Thick - WrapAt[K][0]) / FMath::Max(WrapAt[K + 1][0] - WrapAt[K][0], .01f), 0.f, 1.f);
	if (To) { for (int32 J = 0; J < Joints; ++J) { To[J] = FQuat::Slerp(Wrap[K][J], Wrap[K + 1][J], T); } } return Out * FMath::Lerp(WrapAt[K][1], WrapAt[K + 1][1], T) + Palm * FMath::Lerp(WrapAt[K][2], WrapAt[K + 1][2], T);
}
'''
s=rep(s,'const FMazeGrip* FMazeGrip::Force = nullptr;\n','const FMazeGrip* FMazeGrip::Force = nullptr;\n'+wr)
s=rep(s,'Make(G.Hold, A.Press, -5.f);\n','Make(G.Hold, A.Press, -5.f);\n\t\tconst FMazeWrap* W0 = bF ? FMazeWrap::Female : FMazeWrap::Male; for (int32 K1 = 0; K1 < FMazeWrap::N; ++K1) { Make(W0[K1].Fingers, A.Wrap[K1], 0.f); A.WrapAt[K1][0] = W0[K1].Thick; A.WrapAt[K1][1] = W0[K1].Out; A.WrapAt[K1][2] = W0[K1].Palm; }\n')
s=rep(s,'''	// Looking down at yourself: stand the back up straight''','''	if (const float Tw = M.ItemTwist * M.Item * FMath::Lerp(1.f, .45f, M.Inside); FMath::Abs(Tw) > .05f) { Turn(TEXT("spine_01"), Yaw(Tw * .25f)); Turn(TEXT("spine_02"), Yaw(Tw * .35f)); Turn(TEXT("spine_03"), Yaw(Tw * .4f)); }	// a swing comes from the waist
	// Looking down at yourself: stand the back up straight''')
i=s.index('		const FMazeHand& A = S ? HandL : Hand; const float Tight = Run;'); j=s.index('	if (M.Torch > .01f)\n',i)
s=s[:i]+'''		const FMazeHand& A = S ? HandL : Hand; const float Tight = Run; const bool bFirst = (S == 1) == M.bItemLeft; const float Full = bFirst ? FMath::Clamp(M.Item, 0.f, 1.f) : FMath::Clamp(M.Item * M.Item2, 0.f, 1.f); FQuat Round[FMazeHand::Joints]; if (Full > .01f) { A.Around(bFirst ? M.ItemThick : M.Item2Thick, Round); }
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
'''+s[j:]
out['MazeBody.cpp']=s
# ---------------- hands
s=rd('MazeLoot.h')
s=rep(s,'#include "MazeThings.h"\n','#include "MazeThings.h"\n#include "MazeCarry.h"\n')
s=rep(s,'void Swing() { SwingT = 0.f; bStruck = false; }','void Swing() { SwingT = 0.f; bStruck = false; bBack = !bBack; }')
s=rep(s,'void Attach(AMazeCharacter* B, bool bLeft); void Pose(float Dt);','void Attach(AMazeCharacter* B, bool bLeft); void Pose(float Dt); void Seat(float Slide); void String(float Drawn, bool bArrow);')
s=rep(s,'Out[4]; UPROPERTY() TObjectPtr<UStaticMeshComponent> In[4];','Out[5]; UPROPERTY() TObjectPtr<UStaticMeshComponent> In[5];')
s=rep(s,'float Up = 0.f, Fat = 0.f, Wall = 0.f;','float Up = 0.f, Wall = 0.f, Slid = 0.f; bool bBack = false; FMazeCarry How = {};')
out['MazeLoot.h']=s
s=rd('MazeLoot.cpp')
s=rep(s,'TEXT("Third"), TEXT("Flame") };\n	for (int32 S = 0; S < 2; ++S) { UStaticMeshComponent* Up0 = nullptr; for (int32 K = 0; K < 4; ++K)','TEXT("Third"), TEXT("Flame"), TEXT("Fifth") };\n	for (int32 S = 0; S < 2; ++S) { UStaticMeshComponent* Up0 = nullptr; for (int32 K = 0; K < 5; ++K)')
i=s.index('float AMazeHands::Length() const'); j=s.index('void AMazeHands::Tick(float Dt)')
s=s[:i]+'''float AMazeHands::Length() const { return FMath::Max(MazeCarry(Now).Long, .1f); }
static FVector HandVec(const float (&V)[3]) { return FVector(V[0], V[1], V[2]); }
static void HandFlip(float (&V)[3], int32 Axis) { V[Axis] = -V[Axis]; }
void AMazeHands::Attach(AMazeCharacter* B, bool bLeft)
{
	UMazeAnim* An = B->Anim(); if (!An || !MazeMesh(Now)) { return; } How = MazeCarry(Now);
	// The left hand alone: takes its own side of something big, and anything else the mirrored way.
	if (bLeft && !How.bLeft) { if (How.Two == 2) { FMemory::Memcpy(How.P1, How.P2, sizeof(How.P1)); FMemory::Memcpy(How.Along1, How.Along2, sizeof(How.Along1)); FMemory::Memcpy(How.Knuckles1, How.Knuckles2, sizeof(How.Knuckles1)); How.Thick1 = How.Thick2; } else { const int32 Axis = How.bMirrorX ? 0 : 1; HandFlip(How.P1, Axis); HandFlip(How.Along1, Axis); HandFlip(How.Knuckles1, Axis); } }
	const FName Bone = bLeft ? TEXT("hand_l") : TEXT("hand_r"); bLeftNow = bLeft; bFem = B->bFemaleNow; On = B;
	for (int32 S = 0; S < 2; ++S)
	{
		TObjectPtr<UStaticMeshComponent>* C = S ? In : Out; C[0]->AttachToComponent(S ? B->Own.Get() : B->GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, Bone); for (int32 K = 1; K < 5; ++K) { C[K]->SetRelativeTransform(FTransform::Identity); } C[4]->SetStaticMesh(nullptr);
		UStaticMeshComponent* const Raw[4] = { C[0], C[1], C[2], C[3] }; AMazeLoot::Wear(Now, bLitNow, Raw);
		auto Part = [C](int32 K, const TCHAR* N) { if (UStaticMesh* M = MazePart(N)) { C[K]->SetStaticMesh(M); Colour(C[K]); } };
		if (Now == I::BowAndArrow) { Part(0, TEXT("Tools/BowAndArrow_Bow")); Part(1, TEXT("Tools/BowAndArrow_Grip")); Part(2, TEXT("Tools/BowAndArrow_String")); Part(3, TEXT("Tools/BowAndArrow_String")); Part(4, TEXT("Tools/BowAndArrow_Arrow")); }
		if (Now == I::BowlAndSpoon) { Part(0, TEXT("Camp/BowlAndSpoon_Bowl")); Part(1, TEXT("Camp/BowlAndSpoon_Spoon")); C[1]->SetRelativeLocationAndRotation(FVector(1.5f, 2.5f, 5.5f), FRotationMatrix::MakeFromY(FVector(.25f, .8f, .55f)).ToQuat()); }
	}
	Seat(0.f); if (Now == I::BowAndArrow) { String(0.f, true); }
}
/** Puts the thing in the fist. Slide moves the fist along it. */
void AMazeHands::Seat(float Slide)
{
	AMazeCharacter* B = On.Get(); UMazeAnim* An = B ? B->Anim() : nullptr; if (!An) { return; } Slid = Slide; const FMazeHand& H = bLeftNow ? An->HandL : An->Hand;
	const FQuat Q = FRotationMatrix::MakeFromXY(H.Barrel, H.Out).ToQuat() * FRotationMatrix::MakeFromXY(HandVec(How.Along1), HandVec(How.Knuckles1)).ToQuat().Inverse(); const FVector P = HandVec(How.P1) * How.Size + HandVec(How.Along1) * Slide;
	const FTransform Rel(H.H.Inverse() * Q, H.H.Inverse().RotateVector(H.Around(How.Thick1) - Q.RotateVector(P)), FVector(How.Size)); Out[0]->SetRelativeTransform(Rel); In[0]->SetRelativeTransform(Rel);
}
/** Bends the bowstring to where it is being pulled, with the arrow on it. */
void AMazeHands::String(float Drawn, bool bArrow)
{
	const FVector Nock(-16.8f - Drawn, 0.f, 3.5f); for (TObjectPtr<UStaticMeshComponent>* C : { &Out[0], &In[0] })
	{
		for (int32 K = 2; K < 4; ++K) { const UStaticMesh* M = C[K]->GetStaticMesh(); if (!M) { continue; } const FBox Bx = M->GetBoundingBox(); const FVector Tip(-16.8f, 0.f, K == 2 ? 67.f : -67.f), D = Tip - Nock; const FVector Sc(1.f, 1.f, D.Size() / FMath::Max(Bx.GetSize().Z, 1.)); const FQuat Q = FQuat::FindBetweenVectors(FVector::UpVector, D); C[K]->SetRelativeTransform(FTransform(Q, (Nock + Tip) * .5f - Q.RotateVector(Bx.GetCenter() * Sc), Sc)); }
		C[4]->SetRelativeLocationAndRotation(Nock + FVector(0.f, 1.9f * FMath::Clamp(1.f - Drawn / 60.f, 0.f, 1.f), 1.5f), FQuat::FindBetweenVectors(FVector::UpVector, FVector::ForwardVector)); C[4]->SetRelativeScale3D(FVector(bArrow ? 1.f : .001f));
	}
}
'''+s[j:]
a=s.index('void AMazeHands::Tick(float Dt)'); b=s.index('void AMazeHands::Pose(float Dt)'); t=s[a:b]
t=rep(t,'for (int32 K = 0; K < 4; ++K)','for (int32 K = 0; K < 5; ++K)',2); t=rep(t,'const bool bLeft = B->bTorch;','const bool bLeft = B->bTorch || MazeCarry(Wants).bLeft;')
j=s.index('// ---------------------------------------------------------------- filling the maze')
s=s[:a]+t+'''void AMazeHands::Pose(float Dt)
{
	AMazeCharacter* B = On.Get(); UMazeAnim* An = B ? B->Anim() : nullptr; if (!An) { return; } FMazeMotion& M = An->M; const float A = FMath::SmoothStep(0.f, 1.f, Up); M.Item = Now == I::None ? 0.f : A; if (M.Item <= 0.f) { M.Item2 = M.ItemTwist = 0.f; return; }
	const bool bLocal = B->IsLocallyControlled(); const FRotator Look = bLocal ? FRotator(FRotator::NormalizeAxis(B->GetControlRotation().Pitch), B->GetControlRotation().Yaw, 0.f) : FRotator(FRotator::NormalizeAxis(B->GetBaseAimRotation().Pitch), B->GetActorRotation().Yaw, 0.f); const float Sd = bLeftNow ? -1.f : 1.f;
	const FVector Head = bOwn ? B->Camera->GetComponentLocation() : B->GetActorLocation() + FVector(0.f, 0.f, B->bIsCrouched ? 44.f : B->bFemaleNow ? 70.f : 78.f) + B->GetActorForwardVector() * 8.f; const FRotator Hold(Look.Pitch * (bOwn ? .88f : .5f), Look.Yaw, 0.f);
	// How far through the motion, and what that does to the fist, the thing and the other hand.
	float Y[12]; MazeMove(How.Use == Use_slash && bBack ? uint8(Use_slashB) : How.Use, SwingT, Y); const bool bPair = (How.Two || How.bArm) && !B->bTorch, bHang = How.Thumb[1] < -.9f && !How.Two;
	FVector Rest = HandVec(How.At); if (!bOwn) { Rest += bHang ? FVector(-9.f, 12.f, -28.f) : FVector(-4.f, How.Two ? 0.f : 6.f, -14.f); }
	// Breathing and the stride, a little.
	const float Time = GetWorld()->GetTimeSeconds(), Go = FMath::Clamp(float(B->GetVelocity().Size2D()) / 700.f, 0.f, 1.f), Cy = 2.f * PI * M.Phase; FVector Sway(-3.f * Go, FMath::Sin(Cy) * 1.4f * Go, FMath::Sin(Time * 1.7f) * .25f - FMath::Cos(2.f * Cy) * 1.5f * Go);
	// A wall in front: closer to the chest rather than through the concrete.
	FHitResult H; FCollisionQueryParams Q(NAME_None, false, B); const float Reach = Rest.X + 26.f; const bool bWall = GetWorld()->SweepSingleByChannel(H, Head, Head + Hold.RotateVector(FVector(Reach, Rest.Y * Sd * .5f, Rest.Z * .5f)), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(6.f), Q); Wall = FMath::FInterpTo(Wall, bWall ? 1.f - H.Time : 0.f, Dt, bWall ? 16.f : 7.f); Sway.X -= FMath::Min(Wall * Reach, 17.f);
	auto Side = [Sd](FVector V) { V.Y *= Sd; return V; }; const FQuat Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(Y[4])) * FQuat(FVector::RightVector, FMath::DegreesToRadians(Y[3] - 30.f * Wall)) * FQuat(FVector::ForwardVector, -FMath::DegreesToRadians(Y[5]));
	const FVector Fist = Side(Rest + Sway + FVector(Y[0], Y[1], Y[2])), U = Side(Turn.RotateVector(HandVec(How.Thumb))), F = Side(Turn.RotateVector(HandVec(How.Front))), Down(0.f, 0.f, -34.f * (1.f - A)); if (FMath::Abs(Y[6] - Slid) > .05f) { Seat(Y[6]); }
	// The other hand: on the thing, wherever that has gone, or held out by itself.
	FVector Fist2, U2, F2; const FVector Own(Y[8], Y[9], Y[10]);
	if (How.bArm) { Fist2 = Side(HandVec(How.At2) + Own + Sway + (bOwn ? FVector::ZeroVector : FVector(-4.f, 6.f, -14.f))); U2 = Side(HandVec(How.Thumb2)); F2 = Side(HandVec(How.Front2)); }
	else { const FQuat Lie = FRotationMatrix::MakeFromXY(U, F).ToQuat() * FRotationMatrix::MakeFromXY(HandVec(How.Along1), HandVec(How.Knuckles1)).ToQuat().Inverse(); const bool bShaft = How.Two == 1 && !How.bLeft; Fist2 = Fist + Lie.RotateVector((HandVec(How.P2) - HandVec(How.P1)) * How.Size - HandVec(How.Along1) * Y[6] + (bShaft ? HandVec(How.Along2) * Y[8] : FVector::ZeroVector)) + (bShaft ? FVector::ZeroVector : Side(Own)); U2 = Lie.RotateVector(HandVec(How.Along2)); F2 = Lie.RotateVector(HandVec(How.Knuckles2)); }
	const FTransform X = B->GetMesh()->GetComponentTransform(); auto Pt = [&](const FVector& V) { return X.InverseTransformPosition(Head + Hold.RotateVector(V + Down)); }; auto Dr = [&](const FVector& V) { return X.InverseTransformVectorNoScale(Hold.RotateVector(V)); };
	M.bItemLeft = bLeftNow; M.ItemGrip = Pt(Fist); M.ItemUp = Dr(U); M.ItemFwd = Dr(F); M.ItemThick = How.Thick1; M.ItemTwist = Y[11] * Sd; M.bItemBoth = bPair && How.Two; M.Item2 = bPair ? FMath::Clamp(Y[7], 0.f, 1.f) : 0.f; M.Item2Grip = Pt(Fist2); M.Item2Up = Dr(U2); M.Item2Fwd = Dr(F2); M.Item2Thick = How.Thick2;
	if (Now == I::BowAndArrow) { const bool bDraw = bPair && SwingT < .51f && Y[7] > .9f; const float Twang = SwingT > .51f && SwingT < .75f ? 2.5f * FMath::Sin(SwingT * 160.f) * (1.f - (SwingT - .51f) / .24f) : 0.f; String(bDraw ? FMath::Max(-Y[8], 0.f) : Twang, SwingT < .51f || SwingT >= 1.f); }
}

'''+s[j:]
out['MazeLoot.cpp']=s
# ---------------- using it
s=rd('MazeVitals.h')
s=rep(s,'bool bGhostOk = false, bEating = false; FVector GhostAt = FVector::ZeroVector;','bool bGhostOk = false, bEating = false; FVector GhostAt = FVector::ZeroVector, PutAt = FVector::ZeroVector; float PutYaw = 0.f; EMazeItem Going = EMazeItem::None;	// on its way out of the hand\n	')
s=rep(s,'void Solo(); void Net(); void Things();','void Solo(); void Net(); void Things(); void Carry();')
out['MazeVitals.h']=s
s=rd('MazeVitals.cpp')
s=rep(s,'Pressed = -1.f; HoldA = 0.f; Sees = nullptr; ShowGhost(false); if (Hands','Pressed = -1.f; HoldA = 0.f; Sees = nullptr; ShowGhost(false); Going = EMazeItem::None; if (Hands')
s=rep(s,'!Hands->Busy()) { Hands->Swing(); ServerSwing(); ServerPlace(GhostAt, Yaw); }','!Hands->Busy()) { Hands->Swing(); ServerSwing(); Going = It; PutAt = GhostAt; PutYaw = Yaw; }')
s=rep(s,'case EMazeKind::Light: Sfx(','case EMazeKind::Light: Hands->Swing(); ServerSwing(); Sfx(')
a=s.index("		case EMazeKind::Throw: case EMazeKind::Bow: if (GetWorld()"); b=s.index('\n',a)
s=s[:a]+'''		case EMazeKind::Throw: case EMazeKind::Bow: if (GetWorld()->GetTimeSeconds() > NextSwing) { NextSwing = GetWorld()->GetTimeSeconds() + (T.Kind == EMazeKind::Bow ? 1.8f : .5f); Hands->Swing(); ServerSwing(); Going = It; if (T.Kind == EMazeKind::Bow) { Sfx(TEXT("SW_Clack_Lift_1"), .25f, .6f); } } break;'''+s[b:]
s=rep(s,'case EMazeKind::Keep: if (It == EMazeItem::Whetstone) { Hands->Swing(); ServerUse(','case EMazeKind::Keep: Hands->Swing(); ServerSwing(); if (It == EMazeItem::Whetstone) { ServerUse(')
s=rep(s,'	if (bEating && Hands->SwingT > .6f)','''	// It leaves the hand when the hand gets there: put down at the bottom of the move, thrown at the top of it, loosed at full draw.
	if (Going != EMazeItem::None) { if (Going != It) { Going = EMazeItem::None; } else if (Hands->SwingT > (T.Kind == EMazeKind::Throw ? .42f : .5f)) { Going = EMazeItem::None; if (bPlace) { ServerPlace(PutAt, PutYaw); } else { ServerShoot(Dir); Sfx(TEXT("SW_Clack_Lift_1"), .5f, T.Kind == EMazeKind::Bow ? 1.5f : .8f); } } }
	if (bEating && Hands->SwingT > .6f)''')
s=rep(s,'Contains(TEXT("-MazeThings"));','Contains(TEXT("-MazeThings")) || FString(FCommandLine::Get()).Contains(TEXT("-MazeCarry"));')
s=rep(s,'else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeThings"))) { Things(); }','else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeCarry"))) { Carry(); } else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeThings"))) { Things(); }')
s=rep(s,'void UMazeVitalsTest::Things()\n','''/** -MazeCarry: holds every single thing and uses it, on both bodies, with a picture of each. */
void UMazeVitalsTest::Carry()
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazePack* K = AMazePack::Of(P); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; if (!GM || !C || !K) { return; }
	static int32 N = 1, Pass = 0, Shots = 0; static float Was = 9.f; UMazeSettings* S = UMazeSettings::Get(); if (Step == 0) { if (P->Screen == EMazeScreen::Main && T > 8.f) { GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); ++Step; T = 0.f; } return; } if (Step == 1) { if (T < 11.f) { return; } S->bFemale = false; ++Step; T = 0.f; N = 1; }
	if (Step > 2) { return; } for (float& V : K->Vital) { V = 50.f; } P->SetControlRotation(FRotator(Pass == 2 ? -4.f : -2.f, 90.f, 0.f));
	auto Give = [&] { for (FMazeStack& X : K->Slots) { X = FMazeStack(); } K->Slots[0].Item = EMazeItem(N); K->Slots[0].Many = 2; K->Slots[0].Left = uint8(MazeThing(EMazeItem(N)).Left); K->Held = 0; }; if (T <= Dt0 || K->HeldItem() != EMazeItem(N)) { Give(); }
	static ACameraActor* Front = nullptr; if (Pass == 1 && !Front) { const FVector At = C->GetActorLocation() + FVector(-130.f, 210.f, 50.f); Front = W->SpawnActor<ACameraActor>(At, (C->GetActorLocation() + FVector(0.f, 25.f, 28.f) - At).Rotation()); Front->GetCameraComponent()->SetFieldOfView(50.f); } if (Front) { if (Pass == 1) { P->SetViewTarget(Front); } else { P->SetViewTarget(C); } }
	// Passes: his own view, from outside, her own view, and with the flashlight in the other hand.
	const FString Nm = FString::Printf(TEXT("carry%d_%03d"), Pass, N); if (!K->Hands) { return; } if (Shots == 0 && T > .62f) { Shot(*(Nm + TEXT("_a"))); Shots = 1; Was = 9.f; } else if (Shots == 1 && T > .70f) { K->Hands->Swing(); Shots = 2; Was = 0.f; } else if (Shots >= 2 && Shots < 5) { static const float At[] = { .28f, .48f, .62f }; if (K->Hands->SwingT > At[Shots - 2]) { if (!Pass || Shots == 3) { Shot(*(Nm + FString::Printf(TEXT("_%c"), TEXT('b') + Shots - 2))); } ++Shots; } }
	if (Shots >= 5 && K->Hands->SwingT >= 1.f) { if (K->Hands->Showing() != EMazeItem(N)) { Check(TEXT("carried"), false, MazeThing(EMazeItem(N)).Name); } T = 0.f; Shots = 0; if ((N += Pass ? 3 : 1) >= int32(EMazeItem::Count)) { UE_LOG(LogMazeVitals, Display, TEXT("CARRY pass %d done"), Pass); N = 1; ++Pass; S->bThirdPerson = Pass == 1; S->bFemale = Pass == 2; if (Pass == 2 || Pass == 3) { P->Hello(); } if (Pass == 3) { C->ToggleTorch(); } if (Pass > 3) { S->bFemale = S->bThirdPerson = false; UE_LOG(LogMazeVitals, Display, TEXT("VITALS DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); ++Step; } } }
#endif
}
void UMazeVitalsTest::Things()
''')
s=s.replace('if (T <= Dt0 || K->HeldItem()','if (K->HeldItem()')
if 'Camera/CameraActor.h' not in s: s=rep(s,'#include "Camera/CameraComponent.h"\n','#include "Camera/CameraActor.h"\n#include "Camera/CameraComponent.h"\n')
out['MazeVitals.cpp']=s
for n,t in out.items(): open(O+n,'w',encoding='utf8',newline='').write(t)
json.dump({n:hashlib.md5(open(S+n,'rb').read()).hexdigest() for n in out},open(O+'base.json','w')); print(sorted(os.listdir(O)))

#include "MazeVitals.h"
#include "MazeActors.h"
#include "AudioMixerBlueprintLibrary.h"
#include "MazeCraft.h"
#include "MazeGame.h"
#include "MazeJanitor.h"
#include "MazeLoot.h"
#include "MazeNet.h"
#include "MazeTable.h"
#include "MazeSettings.h"
#include "MazeSky.h"
#include "MazeVoice.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "Rendering/DrawElements.h"
#include "UnrealClient.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazeVitals, Log, All);

// ---------------------------------------------------------------- the things themselves
namespace
{
	const FMazeThing& Thing(EMazeItem I) { return MazeThing(I); }
	const TCHAR* VitalName[] = { TEXT("Health"), TEXT("Hunger"), TEXT("Thirst") };
	const TCHAR* VitalIcon[] = { TEXT("health"), TEXT("food"), TEXT("water") };
	const TCHAR* VitalFull[] = { TEXT("You're not hurt"), TEXT("You're not hungry"), TEXT("You're not thirsty") };
	constexpr float Low = .25f;
	/** R makes one of these, if the first thing is in the hand and the rest is in the pack. The first that can be made is the one offered. */
	struct FRecipe { EMazeItem A; int32 NA; EMazeItem B; int32 NB; EMazeItem Makes; };
	const FRecipe Recipes[] = { { EMazeItem::Stick, 2, EMazeItem::Rock_Small, 1, EMazeItem::Hatchet }, { EMazeItem::Stick, 1, EMazeItem::GrassTuft, 2, EMazeItem::Torch }, { EMazeItem::Stick, 8, EMazeItem::None, 0, EMazeItem::StickBundle }, { EMazeItem::GrassTuft, 2, EMazeItem::Stick, 1, EMazeItem::Torch }, { EMazeItem::Rock_Small, 1, EMazeItem::Stick, 2, EMazeItem::Hatchet },
		{ EMazeItem::FirewoodSplit, 3, EMazeItem::Rock_Small, 1, EMazeItem::Campfire }, { EMazeItem::Plank, 4, EMazeItem::None, 0, EMazeItem::Crate }, { EMazeItem::PlankWeathered, 4, EMazeItem::None, 0, EMazeItem::FencePanel }, { EMazeItem::RopeCoil, 1, EMazeItem::Stick, 2, EMazeItem::BowAndArrow }, { EMazeItem::StickBundle, 1, EMazeItem::None, 0, EMazeItem::PostSharpened } };
}

// ---------------------------------------------------------------- rules, on the host
AMazePack::AMazePack()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bTickEvenWhenPaused = true; bReplicates = true; bOnlyRelevantToOwner = true; SetNetUpdateFrequency(10.f); SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	for (int32 V = 0; V < Vitals; ++V) { Vital[V] = 100.f; Shown[V] = Trail[V] = 1.f; Prev[V] = 1.f; } Slots.SetNum(Cells);
	static const FName N[] = { TEXT("Ghost0"), TEXT("Ghost1"), TEXT("Ghost2"), TEXT("Ghost3") }; for (int32 K = 0; K < 4; ++K) { Ghost[K] = CreateDefaultSubobject<UStaticMeshComponent>(N[K]); Ghost[K]->SetupAttachment(K ? static_cast<USceneComponent*>(Ghost[0]) : GetRootComponent()); Ghost[K]->SetCollisionEnabled(ECollisionEnabled::NoCollision); Ghost[K]->SetCastShadow(false); Ghost[K]->SetVisibility(false); Ghost[K]->SetGenerateOverlapEvents(false); }
}
void AMazePack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazePack, Vital); DOREPLIFETIME(AMazePack, Slots); DOREPLIFETIME(AMazePack, Cause); DOREPLIFETIME(AMazePack, Held); DOREPLIFETIME(AMazePack, Sharp); DOREPLIFETIME(AMazePack, Hands); }
AMazePlayerController* AMazePack::PC() const { return Cast<AMazePlayerController>(GetOwner()); }
AMazePack* AMazePack::Of(const AController* Who) { if (Who) { for (TActorIterator<AMazePack> It(Who->GetWorld()); It; ++It) { if (It->GetOwner() == Who) { return *It; } } } return nullptr; }
void AMazePack::Fresh()
{
	for (float& V : Vital) { V = 100.f; } bFell = false; Cause = Taken; Held = -1; Sharp = 0; Slots.Reset(); Slots.SetNum(Cells); if (bStarterKit) { Kit(); }
}
void AMazePack::Kit()
{
	auto Put = [this](int32 I, EMazeItem It, uint8 N) { Slots[I].Item = It; Slots[I].Many = N; }; Put(0, EMazeItem::Water, 2); Put(1, EMazeItem::Beans, 1); Put(2, EMazeItem::Bandage, 1); Put(4, EMazeItem::Oats, 2);
}
void AMazePack::Harm(float Amount, uint8 Why, bool bKills)
{
	Vital[Health] = FMath::Clamp(Vital[Health] - Amount, bCanDie && bKills ? 0.f : FMath::Min(1.f, Vital[Health]), 100.f); if (Vital[Health] > 0.f) { return; }
	AMazePlayerController* P = PC(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; if (!GM || !C || !P->Me() || P->Me()->bOut) { return; }
	Cause = Why; ForceNetUpdate(); GM->PlayerOut(C, true); if (!P->Me()->bOut) { Cause = Taken; }	// he already had hold of them
}
FText AMazePack::Title(const AController* Who) { static const TCHAR* T[] = { TEXT("HE GOT YOU"), TEXT("YOU STARVED"), TEXT("YOU DIED OF THIRST"), TEXT("YOU DIED"), TEXT("THE PLATES GOT YOU") }; const AMazePack* K = Of(Who); return FText::FromString(T[K ? FMath::Min<int32>(K->Cause, 4) : 0]); }
const TCHAR* AMazePack::Fate(const AController* Who) { static const TCHAR* T[] = { TEXT("was taken"), TEXT("starved"), TEXT("died of thirst"), TEXT("died"), TEXT("was trapped in the plates") }; const AMazePack* K = Of(Who); return T[K ? FMath::Min<int32>(K->Cause, 4) : 0]; }
void AMazePack::Rules(float Dt)
{
	const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); const AMazePlayerController* P = PC(); if (!G || !P) { return; }
	if (G->RunId != Run) { Run = G->RunId; Fresh(); ForceNetUpdate(); }
	if (Held >= 0 && !Has(Held)) { Held = -1; } if (Hands) { Hands->Body = Cast<AMazeCharacter>(P->GetPawn()); Hands->Item = G->bRunning ? HeldItem() : EMazeItem::None; }
	const AMazePlayerState* PS = P->Me(); const AMazeCharacter* C = Cast<AMazeCharacter>(P->GetPawn()); if (!G->bRunning || !PS || PS->bOut || !C || C->bGone) { return; }
	const float Work = C->GetVelocity().Size2D() > 560.f ? SprintCost : 1.f; auto PerMin = [](float M) { return 100.f / (60.f * FMath::Max(M, .01f)); };
	Vital[Food] = FMath::Max(0.f, Vital[Food] - Dt * Work * PerMin(FoodMinutes)); Vital[Water] = FMath::Max(0.f, Vital[Water] - Dt * Work * PerMin(WaterMinutes));
	const int32 Out = (Vital[Food] <= 0.f) + (Vital[Water] <= 0.f);
	if (Out) { Harm(Dt * Out * PerMin(StarveMinutes), Vital[Water] <= 0.f ? Parched : Starved); } else if (Vital[Food] > 40.f && Vital[Water] > 40.f) { Vital[Health] = FMath::Min(100.f, Vital[Health] + Dt * PerMin(HealMinutes)); }
	const float Z = C->GetActorLocation().Z; if (Z < -850.f && !bFell) { bFell = true; if (Take(EMazeItem::RopeCoil, 1)) { ClientSay(TEXT("The rope caught you")); } else { Harm(PitDamage, Hurts, false); } ForceNetUpdate(); } else if (Z > -200.f) { bFell = false; }
}
bool AMazePack::Helps(int32 I) const { if (!Has(I)) { return false; } const FMazeThing& Th = Thing(Slots[I].Item); if (Th.Left && !Slots[I].Left) { return false; } for (int32 V = 0; V < Vitals; ++V) { if (Th.Gives[V] >= 9.f && Vital[V] < 97.f) { return true; } } return false; }
bool AMazePack::ServerUse_Validate(uint8 Slot) { return Slot < Cells; }
void AMazePack::ServerUse_Implementation(uint8 Slot)
{
	const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); const AMazePlayerController* P = PC(); const AMazePlayerState* PS = P ? P->Me() : nullptr; const AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr;
	if (!G || !G->bRunning || !PS || PS->bOut || !C || C->Held() || !Has(Slot)) { return; }
	if (Slots[Slot].Item == EMazeItem::Whetstone) { Sharp = 25; if (--Slots[Slot].Many == 0) { Slots[Slot] = FMazeStack(); } ClientSay(TEXT("Sharp. Good for 25 swings")); ForceNetUpdate(); return; } if (!Helps(Slot)) { return; }
	FMazeStack& S = Slots[Slot]; const FMazeThing& T = Thing(S.Item); const float More = T.Edible() && Count(EMazeItem::BowlAndSpoon) ? 1.15f : 1.f; Feed(T.Gives[0], T.Gives[1] * More, T.Gives[2]);
	if (T.Left) { --S.Left; } else if (--S.Many == 0) { S = FMazeStack(); } ForceNetUpdate();
}
bool AMazePack::ServerMove_Validate(uint8 From, uint8 To) { return From < Cells && To < Cells; }
void AMazePack::ServerMove_Implementation(uint8 From, uint8 To)
{
	if (From == To || !Has(From)) { return; } FMazeStack &A = Slots[From], &B = Slots[To];
	if (A.Item == B.Item && B.Many < Thing(B.Item).Stack) { const uint8 N = uint8(FMath::Min<int32>(A.Many, Thing(B.Item).Stack - B.Many)); B.Many += N; A.Many -= N; if (!A.Many) { A = FMazeStack(); } } else { Swap(A, B); } if (Held == From) { Held = To; } else if (Held == To) { Held = From; } ForceNetUpdate();
}
int32 AMazePack::Give(AController* Who, EMazeItem Item, int32 Many, uint8 Left)
{
	AMazePack* K = Of(Who); if (!K || !K->HasAuthority() || Item == EMazeItem::None || Item >= EMazeItem::Count) { return Many; } const int32 Stack = Thing(Item).Stack;
	for (FMazeStack& S : K->Slots) { if (S.Many && S.Item == Item) { const int32 N = FMath::Clamp(Stack - S.Many, 0, Many); S.Many += uint8(N); Many -= N; } }
	for (int32 J = 0; J < Cells && Many > 0; ++J) { FMazeStack& S = K->Slots[(J + Quick) % Cells]; if (!S.Many) { S.Item = Item; S.Many = uint8(FMath::Min(Stack, Many)); S.Left = Left; Many -= S.Many; } }
	K->ForceNetUpdate(); return Many;
}
void AMazePack::Hurt(AController* Who, float Amount) { AMazePack* K = Of(Who); if (K && K->HasAuthority()) { K->Harm(Amount, Hurts); K->ForceNetUpdate(); } }
void UMazePackGiver::Tick(float Dt)
{
	Super::Tick(Dt); if ((Wait -= Dt) > 0.f) { return; } Wait = .5f; UWorld* W = GetWorld(); if (!W || !W->GetAuthGameMode<AMazeGameMode>()) { return; }
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It) { APlayerController* P = It->Get(); if (P && !AMazePack::Of(P)) { FActorSpawnParameters S; S.Owner = P; if (AMazePack* K = W->SpawnActor<AMazePack>(AMazePack::StaticClass(), FTransform::Identity, S)) { K->Hands = W->SpawnActor<AMazeHands>(AMazeHands::StaticClass(), FTransform::Identity, S); } } }
}

// ---------------------------------------------------------------- what is in the hand, on the host
AMazeCharacter* AMazePack::Who() const { const AMazePlayerController* P = PC(); return P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; }
bool AMazePack::Alive() const { const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); const AMazePlayerController* P = PC(); const AMazePlayerState* PS = P ? P->Me() : nullptr; const AMazeCharacter* C = Who(); return G && G->bRunning && PS && !PS->bOut && C && !C->bGone && !C->Held(); }
int32 AMazePack::Count(EMazeItem It) const { int32 N = 0; for (const FMazeStack& S : Slots) { N += S.Item == It ? S.Many : 0; } return N; }
bool AMazePack::Take(EMazeItem It, int32 N) { if (N <= 0) { return true; } if (It == EMazeItem::None || Count(It) < N) { return false; } for (int32 J = Slots.Num() - 1; J >= 0 && N > 0; --J) { FMazeStack& S = Slots[J]; if (S.Item == It) { const int32 K = FMath::Min<int32>(S.Many, N); S.Many -= uint8(K); N -= K; if (!S.Many) { S = FMazeStack(); } } } ForceNetUpdate(); return true; }
bool AMazePack::TakeHeld() { if (!Has(Held)) { return false; } FMazeStack& S = Slots[Held]; if (--S.Many == 0) { S = FMazeStack(); } ForceNetUpdate(); return true; }
void AMazePack::Feed(float H, float F, float W) { const float G[] = { H, F, W }; for (int32 V = 0; V < Vitals; ++V) { Vital[V] = FMath::Clamp(Vital[V] + G[V], V == Health ? FMath::Min(1.f, Vital[V]) : 0.f, 100.f); } ForceNetUpdate(); }
void AMazePack::Fill() { for (FMazeStack& S : Slots) { if (S.Many && Thing(S.Item).Left) { S.Left = uint8(Thing(S.Item).Left); } } ForceNetUpdate(); }
void AMazePack::Cook() { const FMazeThing& T = Thing(HeldItem()); if (!T.Edible()) { return; } const float K = HeldItem() == EMazeItem::Bread || HeldItem() == EMazeItem::Stew ? 1.05f : Count(EMazeItem::CookingPot) ? 2.1f : 1.7f; const FString N = T.Name; const float F = T.Gives[1] * K, W = T.Gives[2]; if (TakeHeld()) { Feed(3.f, F, W); ClientSay(TEXT("Hot ") + N.ToLower()); } }
void AMazePack::ClientSay_Implementation(const FString& T) { Say(T); }
void AMazePack::ServerHold_Implementation(int8 Slot) { Held = Has(Slot) ? Slot : -1; if (Hands) { Hands->Item = HeldItem(); if (Thing(HeldItem()).Kind == EMazeKind::Light) { Hands->bLit = true; } Hands->ForceNetUpdate(); } }
void AMazePack::ServerAct_Implementation(AMazeLoot* What, bool bTake) { if (Alive() && What && FVector::Dist(What->Box().GetClosestPointTo(Who()->GetActorLocation()), Who()->GetActorLocation()) < 420.f) { What->Act(this, bTake); } }
void AMazePack::ServerSwing_Implementation() { if (Hands) { ++Hands->Swings; Hands->ForceNetUpdate(); if (!Hands->bMine) { Hands->Swing(); } } }
void AMazePack::ServerStrike_Implementation(FVector_NetQuantizeNormal Dir)
{
	const float Now = GetWorld()->GetTimeSeconds(); if (!Alive() || Now < NextSwing) { return; } NextSwing = Now + .3f; const FMazeThing& T = Thing(HeldItem()); if (T.Kind != EMazeKind::Tool) { return; } AMazeCharacter* C = Who(); AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>();
	const FVector From = C->GetActorLocation() + FVector(0.f, 0.f, C->bIsCrouched ? 44.f : 74.f); const float Reach = T.Long() > 100.f ? 320.f : 235.f; const bool bBlade = HeldItem() == EMazeItem::Knife || HeldItem() == EMazeItem::Machete; const int32 Times = Sharp ? 2 : 1;
	if (const AMazeJanitor* J = G->Janitor) { const FVector N = FMath::ClosestPointOnSegment(J->GetActorLocation() + FVector(0.f, 0.f, 20.f), From, From + Dir * Reach); if (J->State != EJanitor::Away && FVector::Dist2D(N, J->GetActorLocation()) < 90.f && AMazeLoot::Stun(GetWorld(), 1.5f + T.Hit * (bBlade && Count(EMazeItem::KnifeSheath) ? 1.5f : 1.f))) { G->Janitor->LaunchCharacter(FVector(Dir.X, Dir.Y, 0.f) * 420.f, true, false); if (Hands) { Hands->Hear(N, uint8(EMazeNoise::Body), HeldItem(), false); } Sharp = uint8(FMath::Max(0, Sharp - 1)); ClientSay(TEXT("Run")); return; } }
	if (AMazeLoot* L = AMazeLoot::Seen(C, From, Dir, Reach)) { if (L->Strike(this, T, Times)) { Sharp = uint8(FMath::Max(0, Sharp - 1)); } else if (Hands) { Hands->Hear(L->Box().GetCenter(), uint8(EMazeNoise::Hit), L->Item, false); } return; }
	if (AMazeBuild* B = T.Smash || T.Chop ? AMazeBuild::Seen(C, From, Dir, Reach) : nullptr) { B->Knock(FMath::Max(T.Smash, T.Chop) * Times); if (Hands) { Hands->Hear(From + Dir * 120.f, uint8(EMazeNoise::Knock), EMazeItem::Crate, false); } return; }
	FHitResult H; FCollisionQueryParams Q(NAME_None, false, C); if (Hands && GetWorld()->LineTraceSingleByChannel(H, From, From + Dir * 175.f, ECC_Camera, Q)) { Hands->Hear(H.ImpactPoint, uint8(H.ImpactNormal.Z > .7f && C->OnGrass() ? EMazeNoise::Dig : EMazeNoise::Mine), EMazeItem::None, true); }
	if (T.Dig >= 2 && Now > NextDig && GetWorld()->LineTraceSingleByChannel(H, From, From + Dir * Reach, ECC_Camera, Q) && H.ImpactNormal.Z > .85f && FMath::Abs(H.ImpactPoint.Z - AMazeFloor::At(this, H.ImpactPoint)) < 30.f) { NextDig = Now + 2.f; for (TActorIterator<AMazeLoot> It(GetWorld()); It; ++It) { if (FVector::Dist2D(It->GetActorLocation(), H.ImpactPoint) < 130.f) { return; } } if (AMazeLoot* L = AMazeLoot::Put(GetWorld(), EMazeItem::SoilRow, H.ImpactPoint, C->GetActorRotation().Yaw)) { L->Hear(this, H.ImpactPoint, EMazeNoise::Plant); } }
}
void AMazePack::ServerShoot_Implementation(FVector_NetQuantizeNormal Dir)
{
	const float Now = GetWorld()->GetTimeSeconds(); if (!Alive() || Now < NextShot) { return; } const EMazeKind K = Thing(HeldItem()).Kind; AMazeCharacter* C = Who(); const FVector From = C->GetActorLocation() + FVector(0.f, 0.f, 66.f) + Dir * 45.f;
	if (K == EMazeKind::Bow) { NextShot = Now + 1.8f; AMazeLoot::Throw(GetWorld(), EMazeItem::BowAndArrow, From, Dir * 4600.f, C); } else if (K == EMazeKind::Throw) { NextShot = Now + .5f; const EMazeItem It = HeldItem(); if (TakeHeld()) { AMazeLoot::Throw(GetWorld(), It, From, Dir * 1750.f + FVector(0.f, 0.f, 190.f), C); } }
}
void AMazePack::ServerPlace_Implementation(FVector_NetQuantize At, float Yaw) { const EMazeItem It = HeldItem(); if (!Alive() || Thing(It).Kind != EMazeKind::Place || FVector::Dist(At, Who()->GetActorLocation()) > 620.f || !TakeHeld()) { return; } if (AMazeLoot* L = AMazeLoot::Put(GetWorld(), It, At, Yaw, false, 0.f, 0, It == EMazeItem::Campfire)) { L->Hear(this, At + FVector(0.f, 0.f, 25.f), EMazeNoise::Drop); if (It == EMazeItem::Campfire) { L->Hear(this, At + FVector(0.f, 0.f, 25.f), EMazeNoise::FireOn); } } }
void AMazePack::ServerDrop_Implementation()
{
	if (!Alive() || !Has(Held)) { return; } const FMazeStack S = Slots[Held]; const AMazeCharacter* C = Who(); const FVector A = C->GetActorLocation(); FVector B = A + C->GetActorForwardVector() * 85.f; FHitResult H; FCollisionQueryParams Q(NAME_None, false, C); if (GetWorld()->LineTraceSingleByChannel(H, A, B, ECC_Camera, Q)) { B = H.ImpactPoint + H.ImpactNormal * 20.f; }
	if (!GetWorld()->LineTraceSingleByChannel(H, B, B - FVector(0.f, 0.f, 260.f), ECC_Camera, Q) || !TakeHeld()) { return; } if (AMazeLoot* L = AMazeLoot::Put(GetWorld(), S.Item, H.ImpactPoint, C->GetActorRotation().Yaw + 90.f, false, 0.f, S.Left, Hands && Hands->bLit && Thing(S.Item).Kind == EMazeKind::Light)) { L->Hear(this, H.ImpactPoint, EMazeNoise::Drop); }
}
void AMazePack::ServerLight_Implementation() { if (Hands && Alive()) { Hands->bLit = !Hands->bLit; Hands->ForceNetUpdate(); } }
void AMazePack::ServerMake_Implementation(uint8 R) { if (!Alive() || R >= UE_ARRAY_COUNT(Recipes)) { return; } const FRecipe& X = Recipes[R]; if (HeldItem() != X.A || Count(X.A) < X.NA || Count(X.B) < X.NB) { return; } const int8 Was = Held; Take(X.A, X.NA); Take(X.B, X.NB); if (Give(PC(), X.Makes, 1)) { AMazeLoot::Put(GetWorld(), X.Makes, Who()->GetActorLocation() - FVector(0.f, 0.f, 90.f), 0.f); return; } if (!Has(Was)) { for (int32 J = 0; J < Slots.Num(); ++J) { if (Slots[J].Item == X.Makes) { Swap(Slots[J], Slots[Was]); Held = Was; break; } } } }
void AMazePack::ServerSamples_Implementation(uint8 Pg)
{
#if !UE_BUILD_SHIPPING
	// For looking at things in the editor: the pack, filled with the next sixteen kinds.
	for (int32 J = 0; J < Cells; ++J) { const int32 K = 1 + (Pg * Cells + J) % (int32(EMazeItem::Count) - 1); Slots[(J + 0) % Cells].Item = EMazeItem(K); Slots[J].Many = uint8(Thing(EMazeItem(K)).Stack); Slots[J].Left = uint8(Thing(EMazeItem(K)).Left); } ForceNetUpdate();
#endif
}

// ---------------------------------------------------------------- the player's own machine
void AMazePack::Sfx(const TCHAR* Name, float Vol, float Pitch) const { if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>()) { G->Play2D(Name, Vol, Pitch); } }
void AMazePack::Say(const FString& T) { Note = T; NoteLeft = 2.2f; }
void AMazePack::Use(int32 I)
{
	if (!Has(I)) { return; } const FMazeThing& Th = Thing(Slots[I].Item); if (Th.Left && !Slots[I].Left) { Say(TEXT("It's empty")); Sfx(TEXT("SW_UI_Back"), .5f); return; }
	if (!Helps(I)) { for (int32 V = 0; V < Vitals; ++V) { if (Th.Gives[V] >= 9.f) { Say(VitalFull[V]); break; } } Sfx(TEXT("SW_UI_Back"), .5f); return; }
	// From the hand it has been heard already, along with the motion.
	if (IsOpen()) { const EMazeItem It = Slots[I].Item; if (Th.Kind != EMazeKind::Heal) { MazeEatNoise(this, It, nullptr, 1.f); } else { MazePlay(this, It == EMazeItem::MedicineBottle ? TEXT("Pills") : It == EMazeItem::Syringe ? TEXT("Syringe") : It == EMazeItem::Medkit ? TEXT("Medkit") : TEXT("Bandage"), nullptr); } } Pop[I] = 1.f; ServerUse(uint8(I));
}
void AMazePack::Grab(int32 I) { const int8 To = Has(I) && I != Held ? int8(I) : int8(-1); if (To == Held) { return; } Held = To; ServerHold(To); if (To < 0) { MazePlay(this, TEXT("Pick_Cloth"), nullptr, .6f); } else { const EMazeItem It = Slots[To].Item; if (It == EMazeItem::Knife || It == EMazeItem::Machete || It == EMazeItem::Sickle) { MazePlay(this, TEXT("Draw_Blade"), nullptr, .9f); } else { MazePickNoise(this, It, nullptr, .8f); } } if (Hands && To >= 0 && Thing(Slots[To].Item).Kind == EMazeKind::Light) { Hands->bLit = true; } }
/** From the open pack: into a quick slot if it isn't in one, then into the hand. */
void AMazePack::HoldFrom(int32 I)
{
	if (!Has(I)) { return; } int32 To = I; if (I >= Quick) { To = INDEX_NONE; for (int32 J = 0; J < Quick; ++J) { if (!Has(J)) { To = J; break; } } if (To < 0) { To = Held >= 0 && Held < Quick ? Held : 0; } Move(I, To); if (!HasAuthority()) { Swap(Slots[I], Slots[To]); Old = Slots; } }
	Held = int8(To); ServerHold(Held); MazePickNoise(this, Slots[To].Item, nullptr, .8f); Shut();
}
int32 AMazePack::Recipe() const { for (int32 R = 0; R < int32(UE_ARRAY_COUNT(Recipes)); ++R) { const FRecipe& X = Recipes[R]; if (X.A == HeldItem() && Count(X.A) >= X.NA && Count(X.B) >= X.NB) { return R; } } return INDEX_NONE; }
FString AMazePack::RecipeName(int32 R) { return R < 0 ? FString() : FString(Thing(Recipes[R].Makes).Name).ToLower(); }
bool AMazePack::Aim(FVector& From, FVector& Dir) const { const AMazeCharacter* C = Who(); if (!C) { return false; } From = C->ViewA < .4f ? C->Camera->GetComponentLocation() : C->GetActorLocation() + FVector(0.f, 0.f, C->bIsCrouched ? 44.f : 74.f); Dir = C->GetControlRotation().Vector(); if (C->ViewA >= .4f) { const FVector Eye = C->Camera->GetComponentLocation(); FHitResult H; FCollisionQueryParams Q(NAME_None, false, C); const FVector Far = Eye + Dir * 1500.f; Dir = ((GetWorld()->LineTraceSingleByChannel(H, Eye + Dir * 200.f, Far, ECC_Camera, Q) ? H.ImpactPoint : Far) - From).GetSafeNormal(); } return true; }
void AMazePack::ShowGhost(bool bShow)
{
	const EMazeItem It = bShow ? HeldItem() : EMazeItem::None; if (It != GhostOf) { GhostOf = It; UStaticMeshComponent* const Raw[4] = { Ghost[0], Ghost[1], Ghost[2], Ghost[3] }; if (It != EMazeItem::None) { AMazeLoot::Wear(It, false, Raw); UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/Pack/MP_Pet.MP_Pet")); for (UStaticMeshComponent* G : Raw) { for (int32 K = 0; M && K < G->GetNumMaterials(); ++K) { G->SetMaterial(K, M); } } } }
	for (UStaticMeshComponent* G : Ghost) { const bool b = It != EMazeItem::None && bGhostOk && G->GetStaticMesh(); if (G->IsVisible() != b) { G->SetVisibility(b); } }
}
void AMazePack::InHand(AMazePlayerController* P, float Dt, bool bKeys)
{
	Tap.Reset(); HoldFor.Reset(); const EMazeItem It = HeldItem(); const FMazeThing& T = Thing(It); if (Hands) { Hands->Mine = ShowA > 0.f ? It : EMazeItem::None; }
	FVector From, Dir; if (!bKeys || !Hands || !Aim(From, Dir)) { Pressed = -1.f; HoldA = 0.f; Sees = nullptr; ShowGhost(false); Going = EMazeItem::None; if (Hands && Hands->SwingT >= 1.f) { bEating = false; } return; }
	AMazeCharacter* C = Who(); AMazeLoot* L = P->bNearMap ? nullptr : AMazeLoot::Seen(C, From, Dir, 270.f); Sees = L; if (L) { L->Prompt(this, Tap, HoldFor); }
	auto Hit = [P](const FKey& A, const FKey& B) { return P->WasInputKeyJustPressed(A) || P->WasInputKeyJustPressed(B); };
	// E: a tap does what the thing is for, holding it takes the thing itself.
	if (L && Hit(EKeys::E, EKeys::Gamepad_FaceButton_Top)) { if (HoldFor.IsEmpty()) { if (Tap.StartsWith(TEXT("-"))) { Say(Tap.Mid(1)); Sfx(TEXT("SW_UI_Back"), .4f); } else { ServerAct(L, false); } Pressed = -1.f; } else { Pressed = 0.f; On = L; } }
	if (Pressed >= 0.f)
	{
		if (On.Get() != L) { Pressed = -1.f; } else if (P->IsInputKeyDown(EKeys::E) || P->IsInputKeyDown(EKeys::Gamepad_FaceButton_Top)) { Pressed += Dt; if (Pressed > .55f) { ServerAct(L, true); Pressed = -1.f; } } else { if (Tap.StartsWith(TEXT("-"))) { Say(Tap.Mid(1)); Sfx(TEXT("SW_UI_Back"), .4f); } else if (Pressed < .3f || Tap.IsEmpty()) { ServerAct(L, false); } Pressed = -1.f; }
	}
	HoldA = Pressed > .12f ? FMath::Clamp((Pressed - .12f) / .43f, 0.f, 1.f) : 0.f; const bool bBuilds = InBuild(P, Dt, From, Dir, L);
	// The wheel goes along the quick slots, or turns what is about to be put down.
	const bool bPlace = T.Kind == EMazeKind::Place; const int32 Wheel = int32(P->WasInputKeyJustPressed(EKeys::MouseScrollDown)) - int32(P->WasInputKeyJustPressed(EKeys::MouseScrollUp)), Step = Wheel + int32(P->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)) - int32(P->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left));
	if (bPlace && Wheel) { GhostTurn += Wheel * 15.f; } else if (Step && !bBuilds) { for (int32 K = 1; K <= Quick; ++K) { const int32 J = ((Held < 0 ? (Step > 0 ? -1 : Quick) : Held % Quick) + Step * K + Quick * 4) % Quick; if (Has(J)) { if (J != Held) { Grab(J); } break; } } }
	if (bPlace)
	{
		const float Rad = FMath::Min(FMath::Max(T.Size.X, T.Size.Y) * .5f, 90.f), Far = FMath::Clamp(180.f + Rad, 200.f, 380.f); FCollisionQueryParams Q(NAME_None, false, C); FHitResult H; FVector At = From + Dir * Far; float Yaw = C->GetActorRotation().Yaw + 180.f + GhostTurn; const bool bHit = GetWorld()->LineTraceSingleByChannel(H, From, At, ECC_Camera, Q); bool bWall = false;
		if (bHit) { At = H.ImpactPoint; if (H.ImpactNormal.Z < .7f) { bWall = true; const bool bFlat = It == EMazeItem::HangingVine; At += H.ImpactNormal * (bFlat ? 12.f : FMath::Min(T.Size.X, T.Size.Y) * .5f + 4.f); if (bFlat) { Yaw = H.ImpactNormal.Rotation().Yaw + 90.f; } } }
		bGhostOk = GetWorld()->LineTraceSingleByChannel(H, At + FVector(0.f, 0.f, 8.f), At - FVector(0.f, 0.f, 420.f), ECC_Camera, Q) && H.ImpactNormal.Z > .7f; if (bGhostOk) { GhostAt = H.ImpactPoint; Ghost[0]->SetWorldLocationAndRotation(GhostAt, FRotator(0.f, Yaw, 0.f)); } ShowGhost(!Hands->Busy());
		if (bGhostOk && Hit(EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger) && !Hands->Busy()) { Hands->Swing(); ServerSwing(); Going = It; PutAt = GhostAt; PutYaw = Yaw; }
	}
	else { ShowGhost(false); }
	const bool bGo = Hit(EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger) || (T.Kind == EMazeKind::Tool && P->IsInputKeyDown(EKeys::LeftMouseButton));
	if (bGo && It != EMazeItem::None && !bPlace && !bBuilds && !Hands->Busy())
	{
		switch (T.Kind)
		{
		case EMazeKind::Tool: Hands->Swing(); ServerSwing(); break;
		case EMazeKind::Food: case EMazeKind::Heal: case EMazeKind::Vessel: if (Helps(Held)) { bEating = true; Hands->Swing(); ServerSwing(); } else { Use(Held); } break;
		case EMazeKind::Light: Hands->Swing(); ServerSwing(); ServerLight(); break;
		case EMazeKind::Throw: case EMazeKind::Bow: if (GetWorld()->GetTimeSeconds() > NextSwing) { NextSwing = GetWorld()->GetTimeSeconds() + (T.Kind == EMazeKind::Bow ? 1.8f : .5f); Hands->Swing(); ServerSwing(); Going = It; } break;
		case EMazeKind::Keep: Hands->Swing(); ServerSwing(); if (It == EMazeItem::Whetstone) { ServerUse(uint8(Held)); } else { Say(FString(T.About[0]) + TEXT(" ") + T.About[1]); } break;
		default: break;
		}
	}
	// The blow lands partway through the swing, the mouthful near the end of it.
	if (!Hands->bStruck && T.Kind == EMazeKind::Tool && Hands->SwingT > .46f) { Hands->bStruck = true; ServerStrike(Dir); FHitResult H; FCollisionQueryParams Q(NAME_None, false, C); if (!AMazeLoot::Seen(C, From, Dir, 235.f) && GetWorld()->LineTraceSingleByChannel(H, From, From + Dir * 175.f, ECC_Camera, Q)) { MazeNoise(this, H.ImpactPoint, H.ImpactNormal.Z > .7f && C->OnGrass() ? EMazeNoise::Dig : EMazeNoise::Mine, EMazeItem::None); C->Thud(.12f); } }
	// It leaves the hand when the hand gets there: put down at the bottom of the move, thrown at the top of it, loosed at full draw.
	if (Going != EMazeItem::None) { if (Going != It) { Going = EMazeItem::None; } else if (Hands->SwingT > (T.Kind == EMazeKind::Throw ? .42f : .5f)) { Going = EMazeItem::None; if (bPlace) { ServerPlace(PutAt, PutYaw); } else { ServerShoot(Dir); } } }
	if (bEating && Hands->SwingT > .6f) { bEating = false; Use(Held); }
	const int32 R = Recipe(); if (R >= 0 && P->WasInputKeyJustPressed(EKeys::R)) { MazePlay(this, TEXT("Craft"), nullptr); ServerMake(uint8(R)); }
	if (It != EMazeItem::None && Hit(EKeys::G, EKeys::Gamepad_DPad_Down)) { ServerDrop(); }
#if !UE_BUILD_SHIPPING
	if (P->WasInputKeyJustPressed(EKeys::F7)) { ServerSamples(uint8(NextPage++)); Say(TEXT("Sixteen more things")); }
#endif
}
void AMazePack::Move(int32 A, int32 B) { if (A == B || !Has(A) || !Slots.IsValidIndex(B)) { return; } MazePickNoise(this, Slots[A].Item, nullptr, .9f); Pop[B] = 1.f; ServerMove(uint8(A), uint8(B)); }
void AMazePack::Open()
{
	AMazePlayerController* P = PC(); UGameViewportClient* V = GetWorld()->GetGameViewport(); if (Pack || !P || !V) { return; } bEating = false;
	if (AMazeCharacter* C = Cast<AMazeCharacter>(P->GetPawn())) { C->bJumpHeld = false; C->StopJumping(); }
	bWantShut = false; OpenFor = 0.f; V->AddViewportWidgetContent(SAssignNew(Pack, SMazePack).Of(this), 8); P->FlushPressedKeys(); P->SetShowMouseCursor(true);
	FInputModeUIOnly Mode; Mode.SetWidgetToFocus(Pack); Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); P->SetInputMode(Mode); MazePlay(this, TEXT("Pack_Open"), nullptr);
}
void AMazePack::Close(bool bGameKeys)
{
	if (!Pack) { return; } if (UGameViewportClient* V = HudWorld.IsValid() ? HudWorld->GetGameViewport() : nullptr) { V->RemoveViewportWidgetContent(Pack.ToSharedRef()); } Pack.Reset(); bWantShut = false;
	if (!bGameKeys) { return; }	// a menu has come up and has set its own
	if (UMazeVoice* Vo = UMazeVoice::Get(this)) { Vo->bMenuKey = false; } if (AMazePlayerController* P = PC()) { P->SetShowMouseCursor(false); P->SetInputMode(FInputModeGameOnly()); P->FlushPressedKeys(); } MazePlay(this, TEXT("Pack_Close"), nullptr);
}
void AMazePack::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority() && Hands) { Hands->Destroy(); } Close(false); if (Hud && HudWorld.IsValid()) { if (UGameViewportClient* V = HudWorld->GetGameViewport()) { V->RemoveViewportWidgetContent(Hud.ToSharedRef()); } } Hud.Reset(); Super::EndPlay(Reason);
}
void AMazePack::Tick(float Dt)
{
	Super::Tick(Dt); AMazePlayerController* P = PC(); if (!P) { if (HasAuthority()) { Destroy(); } return; }
	if (HasAuthority() && !GetWorld()->IsPaused()) { Rules(Dt); }	// a run that ends pauses the game, and the pack still has to shut
	if (P->IsLocalController()) { Local(P, Dt); }
}
void AMazePack::Local(AMazePlayerController* P, float Dt)
{
	if (!Hud) { if (UGameViewportClient* V = GetWorld()->GetGameViewport()) { HudWorld = GetWorld(); V->AddViewportWidgetContent(SAssignNew(Hud, SMazeVitals).Of(this), 4); } AddTickPrerequisiteActor(P); }
	const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); const AMazePlayerState* PS = P->Me(); const AMazeCharacter* C = Cast<AMazeCharacter>(P->GetPawn());
	const bool bLive = G && G->bRunning && PS && !PS->bOut && C && !C->bGone && !C->Held() && P->Screen == EMazeScreen::None && !P->bWatching && P->Intro < 0.f && !P->bMapping && !AMazeHand::Busy(P);
	if (Pack && (!bLive || bWantShut)) { Close(P->Screen == EMazeScreen::None); }
	ShowA = FMath::FInterpConstantTo(ShowA, bLive ? 1.f : 0.f, Dt, bLive ? 2.5f : 6.f); OpenA = FMath::FInterpConstantTo(OpenA, Pack ? 1.f : 0.f, Dt, 7.f); OpenFor += Dt; NoteLeft = FMath::Max(0.f, NoteLeft - Dt);

	// The bars. What was just lost stays behind in paint for a moment, then runs out.
	if (G && G->RunId != SeenRun) { SeenRun = G->RunId; Old.Reset(); for (int32 V = 0; V < Vitals; ++V) { Shown[V] = Trail[V] = Prev[V] = Vital[V] / 100.f; Hold[V] = 0.f; } }
	for (int32 V = 0; V < Vitals; ++V)
	{
		const float Now = Vital[V] / 100.f; if (FMath::Abs(Now - Prev[V]) > .02f) { if (Now < Prev[V]) { Hold[V] = .7f; } } if (FMath::CeilToInt(Now * 4.f) != FMath::CeilToInt(Prev[V] * 4.f)) { if (Now < Prev[V] && Now <= Low) { Sfx(TEXT("SW_UI_Back"), .6f, .7f); } }
		if (V == Health && Prev[V] - Now > .03f) { MazePlay(this, TEXT("Hurt"), nullptr, FMath::Clamp(.5f + (Prev[V] - Now) * 2.f, .5f, 1.f)); }
		if (V != Health && Now <= 0.f && Prev[V] > 0.f && Vital[Health] > 0.f) { Say(V == Food ? TEXT("You're starving") : TEXT("You're dying of thirst")); NoteLeft = 5.f; }
		Prev[V] = Now; Shown[V] = FMath::FInterpTo(Shown[V], Now, Dt, 9.f); Hold[V] -= Dt; if (Trail[V] < Shown[V]) { Trail[V] = Shown[V]; } else if (Hold[V] <= 0.f) { Trail[V] = FMath::FInterpConstantTo(Trail[V], Shown[V], Dt, .45f); }
	}

	// Say what has turned up.
	bool bNew = Old.Num() != Slots.Num(); for (int32 I = 0; !bNew && I < Slots.Num(); ++I) { bNew = Old[I].Item != Slots[I].Item || Old[I].Many != Slots[I].Many || Old[I].Left != Slots[I].Left; }
	if (bNew && Old.Num() == Slots.Num())
	{
		FString New; for (int32 K = 1; K < int32(EMazeItem::Count); ++K) { int32 A = 0, B = 0; for (int32 I = 0; I < Slots.Num(); ++I) { A += int32(Old[I].Item) == K ? Old[I].Many : 0; B += int32(Slots[I].Item) == K ? Slots[I].Many : 0; } if (B > A) { New += FString::Printf(TEXT("%s%s +%d"), New.IsEmpty() ? TEXT("") : TEXT("   "), Thing(EMazeItem(K)).Name, B - A); } } if (!New.IsEmpty()) { Say(New); }
		for (int32 I = 0; I < Slots.Num(); ++I) { if (Slots[I].Many > Old[I].Many) { Pop[I] = 1.f; } }
	}
	if (bNew) { Old = Slots; } for (float& X : Pop) { X = FMath::Max(0.f, X - Dt * 4.f); }
	if (Pack) { if (FApp::HasFocus() && OpenFor > .1f && !Pack->HasKeyboardFocus() && !Pack->HasMouseCapture()) { FSlateApplication::Get().SetKeyboardFocus(Pack, EFocusCause::SetDirectly); } }
	else if (bLive && bWasLive)
	{
		if (P->WasInputKeyJustPressed(EKeys::Q) || P->WasInputKeyJustPressed(EKeys::I) || P->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left)) { Open(); }
		else if (P->WasInputKeyJustPressed(EKeys::C)) { Open(); if (Pack) { Pack->bCraft = true; } }
		else { static const FKey Num[Quick] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four }; for (int32 I = 0; I < Quick; ++I) { if (P->WasInputKeyJustPressed(Num[I])) { Grab(I); } } }
	}
	InHand(P, Dt, bLive && bWasLive && !Pack); bWasLive = bLive;
}

// ---------------------------------------------------------------- drawing
namespace
{
	const FLinearColor Ink(.90f, .89f, .85f), Dim(.52f, .52f, .49f), Oxide(.76f, .135f, .022f), Soot(.012f, .011f, .010f);
	/** Blood, suit yellow and pit water. All of them turn to the maze's orange paint when there is a quarter left. */
	const FLinearColor VitalInk[] = { FLinearColor(.66f, .045f, .035f), FLinearColor(.80f, .50f, .10f), FLinearColor(.30f, .55f, .66f) };
	enum EType { Stencil, Bold, Plain };
	FSlateFontInfo Face(EType T, int32 Size, int32 Spacing = 10)
	{
		static const TCHAR* File[] = { TEXT("MazeStencil-Black"), TEXT("MazeSans-Bold"), TEXT("MazeSans-Medium") }; static TSharedPtr<const FCompositeFont> F[3];
		if (!F[T]) { F[T] = MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("Maze/UI") / File[T] + TEXT(".ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad); } FSlateFontInfo I(F[T], Size); I.LetterSpacing = Spacing; return I;
	}
	const FSlateBrush* White() { static const FSlateColorBrush B(FLinearColor::White); return &B; }
	const FSlateBrush* Art(const TCHAR* Name)
	{
		// Kept for as long as the program runs, on purpose.
		static TMap<FString, FSlateBrush*>& All = *new TMap<FString, FSlateBrush*>(); FSlateBrush*& B = All.FindOrAdd(Name); if (!B) { B = new FSlateVectorImageBrush(FPaths::ProjectContentDir() / TEXT("Maze/UI/Vitals") / Name + TEXT(".svg"), FVector2f(64.f, 64.f)); } return B;
	}
	/** The rendered pictures. Also kept, so a new level never pulls one out from under the screen. */
	const FSlateBrush* Pic(const FString& Name)
	{
		static TMap<FString, FSlateBrush*>& All = *new TMap<FString, FSlateBrush*>(); FSlateBrush*& B = All.FindOrAdd(Name);
		if (!B) { const FString Full = TEXT("T_Pack") + Name; UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Maze/Pack/%s.%s"), *Full, *Full)); if (!T) { UE_LOG(LogMazeVitals, Warning, TEXT("missing picture %s"), *Full); } else { T->AddToRoot(); } B = new FSlateBrush(); B->DrawAs = T ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType; B->ImageSize = FVector2f(256.f, 256.f); if (T) { B->SetResourceObject(T); } }
		return B;
	}
	struct FPen
	{
		const FGeometry& Geo; FSlateWindowElementList& Out; int32 Layer; float A;
		void Box(FVector2D At, FVector2D S, const FLinearColor& C, int32 L, const FSlateBrush* B = White()) const { if (S.X > 0. && S.Y > 0.) { FSlateDrawElement::MakeBox(Out, Layer + L, Geo.ToPaintGeometry(S, FSlateLayoutTransform(At)), B, ESlateDrawEffect::None, C.CopyWithNewOpacity(C.A * A)); } }
		/** A box with round corners. Edge is the line round it. */
		void Round(FVector2D At, FVector2D S, double R, const FLinearColor& C, int32 L, const FLinearColor& Edge = FLinearColor::Transparent, float Wide = 0.f) const { if (S.X > 0. && S.Y > 0.) { const FSlateRoundedBoxBrush B(FLinearColor::White, float(R), Edge.CopyWithNewOpacity(Edge.A * A), Wide); FSlateDrawElement::MakeBox(Out, Layer + L, Geo.ToPaintGeometry(S, FSlateLayoutTransform(At)), &B, ESlateDrawEffect::None, C.CopyWithNewOpacity(C.A * A)); } }
		void Icon(const TCHAR* Name, FVector2D At, double S, const FLinearColor& C, int32 L) const { Box(At + FVector2D(1.5, 1.5), FVector2D(S, S), FLinearColor(0.f, 0.f, 0.f, .55f * C.A), L, Art(Name)); Box(At, FVector2D(S, S), C, L + 1, Art(Name)); }
		static FVector2D Measure(const FString& T, const FSlateFontInfo& F) { return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(T, F)); }
		/** Align: 0 left, .5 middle, 1 right. */
		FVector2D Text(const FString& T, const FSlateFontInfo& F, FVector2D At, const FLinearColor& C, int32 L, float Align = 0.f) const
		{
			const FVector2D S = Measure(T, F); At.X -= S.X * Align; for (int32 K = 0; K < 2; ++K) { FSlateDrawElement::MakeText(Out, Layer + L + K, Geo.ToPaintGeometry(S, FSlateLayoutTransform(At + FVector2D(1 - K, 1 - K))), T, F, ESlateDrawEffect::None, K ? C.CopyWithNewOpacity(C.A * A) : FLinearColor(0.f, 0.f, 0.f, .75f * C.A * A)); } return S;
		}
		/** The same key caps as the rest of the game. Returns the width. */
		double Key(const FString& T, FVector2D At, int32 Pt, float Fade, int32 L) const { const FSlateFontInfo F = Face(Bold, Pt, 30); const FVector2D S = Measure(T, F), B(FMath::Max(S.X + 18., S.Y + 5.), S.Y + 5.); Box(At, B, FLinearColor(.75f, .74f, .70f, .7f * Fade), L); Box(At + FVector2D(1.5, 1.5), B - FVector2D(3., 3.), Soot.CopyWithNewOpacity(Fade), L + 1); Text(T, F, At + (B - S) * .5, Ink.CopyWithNewOpacity(Fade), L + 2); return B.X; }
		/** A round bar. What was just lost stays pale for a moment, what the chosen thing would add glows. */
		void Gauge(FVector2D At, double W, double H, float Now, float Was, float Plus, const FLinearColor& C, int32 L) const
		{
			const double In = 3., Thick = H - In * 2.; Round(At, FVector2D(W, H), H * .5, Soot.CopyWithNewOpacity(.66f), L, Ink.CopyWithNewOpacity(.26f), 1.5f);
			auto Fill = [&](float To, const FLinearColor& Col, int32 Up) { if (To > .001f) { Round(At + FVector2D(In, In), FVector2D(FMath::Max(Thick, (W - In * 2.) * FMath::Min(To, 1.f)), Thick), Thick * .5, Col, L + Up); } };
			if (Plus > 0.f) { Fill(Now + Plus, C.CopyWithNewOpacity(.42f + .14f * FMath::Sin(FPlatformTime::Seconds() * 5.)), 1); } else if (Was > Now + .002f) { Fill(Was, Ink.CopyWithNewOpacity(.85f), 1); } Fill(Now, C, 2);
		}
		/** The round badge in front of a bar. */
		void Badge(int32 V, FVector2D At, double D, float Now, const FLinearColor& C, int32 L) const { const double In = D * .2; Round(At, FVector2D(D, D), D * .5, Soot.CopyWithNewOpacity(.66f), L, Now <= Low ? C : Ink.CopyWithNewOpacity(.26f), 1.5f); Box(At + FVector2D(In, In), FVector2D(D - In * 2., D - In * 2.), Now <= Low ? C : Ink, L + 1, Art(VitalIcon[V])); }
		/** The thing in a slot, with how many in the corner. */
		void Item(const AMazePack* K, int32 I, FVector2D At, double S, float Fade, int32 L) const
		{
			if (!K->Has(I)) { return; } const double Sz = S * (.92 + .08 * K->Pop[I]); Box(At + FVector2D(S - Sz, S - Sz) * .5, FVector2D(Sz, Sz), FLinearColor(1.f, 1.f, 1.f, Fade), L, Pic(FString(TEXT("_")) + Thing(K->Slots[I].Item).Icon));
			const FMazeStack& St = K->Slots[I]; const int32 Num = Thing(St.Item).Left ? St.Left : St.Many; if (Num < 2 && !Thing(St.Item).Left) { return; }
			const FSlateFontInfo F = Face(Bold, FMath::RoundToInt(S * .07 + 8.)); const FString T = FString::FromInt(Num); const FVector2D M = Measure(T, F), B(FMath::Max(M.X + 12., M.Y), M.Y), O(At + FVector2D(S - B.X - 5., S - B.Y - 5.)); Round(O, B, B.Y * .5, Soot.CopyWithNewOpacity(.85f * Fade), L + 1); Text(T, F, O + (B - M) * .5, Ink.CopyWithNewOpacity(Fade), L + 2);
		}
	};
	FLinearColor Tint(int32 V, float Now) { if (Now > Low) { return VitalInk[V]; } const float Beat = .5f + .5f * FMath::Sin(FPlatformTime::Seconds() * (Now <= .1f ? 9. : 5.)); return FMath::Lerp(Oxide, FLinearColor(1.f, .30f, .08f), Beat); }
}
int32 SMazeVitals::OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const AMazePack* K = Of.Get(); const AMazePlayerController* P = K ? K->PC() : nullptr; if (!P || P->Screen != EMazeScreen::None || K->ShowA <= .001f || K->OpenA >= .999f) { return Layer; }
	const FVector2D Size = Geo.GetLocalSize(); const FPen Pen{ Geo, Out, Layer, K->ShowA * (1.f - K->OpenA) };
	// Top left: health, food, water, one under the other.
	for (int32 V = 0; V < AMazePack::Vitals; ++V) { const double Y = 36. + V * 44.; const FLinearColor C = Tint(V, K->Shown[V]); Pen.Badge(V, FVector2D(40., Y), 34., K->Shown[V], C, 0); Pen.Gauge(FVector2D(84., Y + 8.), 320., 18., K->Shown[V], K->Trail[V], 0.f, C, 0); }
	// Bottom middle: the four quick slots. The one in the hand stands up out of the row.
	const double S = 88., Gap = 12., Mid = Size.X * .5, X0 = Mid - 2. * S - 1.5 * Gap, Y0 = Size.Y - 36. - S;
	for (int32 I = 0; I < AMazePack::Quick; ++I)
	{
		const bool bHas = K->Has(I), bHeld = bHas && I == K->Held; const FVector2D At(X0 + I * (S + Gap), Y0 - (bHeld ? 8. : 0.));
		Pen.Round(At, FVector2D(S, S), 18., Soot.CopyWithNewOpacity(bHeld ? .80f : bHas ? .62f : .40f), 0, bHeld ? Oxide * 1.25f : Ink.CopyWithNewOpacity(bHas ? .34f : .18f), bHeld ? 3.5f : 1.5f);
		if (bHas) { Pen.Item(K, I, At, S, 1.f, 2); } Pen.Text(FString::FromInt(I + 1), Face(Bold, 13), At + FVector2D(12., 8.), Ink.CopyWithNewOpacity(bHas ? .95f : .45f), 5);
	}
	{ const FSlateFontInfo F = Face(Bold, 14, 30); const FVector2D M = FPen::Measure(TEXT("Q"), F); const double W = FMath::Max(M.X + 18., M.Y + 5.), X = X0 + 4. * S + 3. * Gap + 20.; Pen.Icon(TEXT("pack"), FVector2D(X + W * .5 - 13., Y0 + S * .5 - 30.), 26., Ink, 1); Pen.Key(TEXT("Q"), FVector2D(X, Y0 + S * .5 + 4.), 14, 1.f, 1); const double X2 = X + W + 20.; Pen.Icon(TEXT("craft"), FVector2D(X2 + W * .5 - 13., Y0 + S * .5 - 30.), 26., Ink, 1); Pen.Key(TEXT("C"), FVector2D(X2, Y0 + S * .5 + 4.), 14, 1.f, 1); }
	// What is in the hand and what the keys do with it, over the slots.
	const FMazeThing& Th = Thing(K->HeldItem()); double Line = Y0 - 50.;
	if (K->Has(K->Held) && !K->Pack)
	{
		const FSlateFontInfo F = Face(Plain, 17), KeyF = Face(Bold, 14, 30); TArray<TPair<FString, FString>> Can; if (K->Building()) { Can.Emplace(FString(TEXT("CLICK")), FString(TEXT("Build"))); Can.Emplace(FString(TEXT("WHEEL")), FString(TEXT("Choose"))); Can.Emplace(FString(TEXT("RIGHT CLICK")), FString(TEXT("Turn"))); Can.Emplace(FString(TEXT("R")), FString(TEXT("Smash things"))); } else if (Th.Kind != EMazeKind::Keep || K->HeldItem() == EMazeItem::Whetstone) { Can.Emplace(FString(TEXT("CLICK")), FString(Th.Verb)); } if (const int32 R = K->Recipe(); R >= 0) { Can.Emplace(FString(TEXT("R")), TEXT("Make a ") + AMazePack::RecipeName(R)); } if (K->HeldItem() == EMazeItem::Hammer && !K->bBuild) { Can.Emplace(FString(TEXT("R")), FString(TEXT("Build"))); } Can.Emplace(FString(TEXT("G")), FString(TEXT("Drop")));
		double Wide = 22. * (Can.Num() - 1); for (const TPair<FString, FString>& D : Can) { const FVector2D Q = FPen::Measure(D.Key, KeyF); Wide += FMath::Max(Q.X + 18., Q.Y + 5.) + 9. + FPen::Measure(D.Value, F).X; }
		double X = Mid - Wide * .5; for (const TPair<FString, FString>& D : Can) { X += Pen.Key(D.Key, FVector2D(X, Line + 2.), 14, 1.f, 3) + 9.; X += Pen.Text(D.Value, F, FVector2D(X, Line + 1.), Ink, 4).X + 22.; } Line -= 36.;
	}
	// What the hammer can build. The chosen one stands out, and over it what it costs.
	if (K->Building() && !K->Pack)
	{
		const int32 N = int32(EMazeBuild::Count); const double Z = 62., G = 8., Lx = Mid - (N * Z + (N - 1) * G) * .5, Ty = Line - 36.; const FMazePart& Pt = MazePartOf(K->BuildPick); const bool bPay = K->Afford(K->BuildPick);
		for (int32 I = 0; I < N; ++I) { const bool bOn = I == K->BuildPick; const FVector2D At(Lx + I * (Z + G), Ty - (bOn ? 5. : 0.)); Pen.Round(At, FVector2D(Z, Z), 13., Soot.CopyWithNewOpacity(bOn ? .82f : .55f), 0, bOn ? Oxide * 1.25f : Ink.CopyWithNewOpacity(.22f), bOn ? 3.f : 1.5f); Pen.Box(At + FVector2D(6., 6.), FVector2D(Z - 12., Z - 12.), FLinearColor(1.f, 1.f, 1.f, K->Afford(uint8(I)) ? 1.f : .38f), 2, Pic(FString(TEXT("_")) + MazePartOf(uint8(I)).Icon)); }
		const FString Nm = Pt.Name, Cost = FString::Printf(TEXT("%d plank%s%s"), Pt.Planks, Pt.Planks == 1 ? TEXT("") : TEXT("s"), Pt.Nails ? TEXT(", 1 nail") : TEXT("")), Own = FString::Printf(TEXT("you have %d"), K->Planks()); const FSlateFontInfo F = Face(Bold, 20), F2 = Face(Plain, 17); const double Wn = FPen::Measure(Nm, F).X, Wc = FPen::Measure(Cost, F2).X, Wo = FPen::Measure(Own, F2).X; double X = Mid - (Wn + Wc + Wo + 28.) * .5; const double Ny = Ty - 42.;
		Pen.Text(Nm, F, FVector2D(X, Ny), Ink, 4); X += Wn + 14.; Pen.Text(Cost, F2, FVector2D(X, Ny + 4.), bPay ? Ink : Oxide * 1.3f, 4); X += Wc + 14.; Pen.Text(Own, F2, FVector2D(X, Ny + 4.), FLinearColor(.62f, .61f, .57f), 4); Line = Ny - 36.; if (!K->BuildWhy.IsEmpty() && K->NoteLeft <= 0.f) { Pen.Text(K->BuildWhy, F2, FVector2D(Mid, Line + 4.), FLinearColor(.72f, .71f, .67f), 4, .5f); }
	}
	// What you are looking at.
	if (!K->Tap.IsEmpty() || !K->HoldFor.IsEmpty())
	{
		const FSlateFontInfo F = Face(Bold, 20), F2 = Face(Plain, 17); const double Cx = Size.X * .5; double Y = Size.Y * .60; const bool bNo = K->Tap.StartsWith(TEXT("-"));
		if (!K->Tap.IsEmpty()) { const FString T = bNo ? K->Tap.Mid(1) : K->Tap; const FVector2D M = FPen::Measure(T, F), Q = FPen::Measure(TEXT("E"), Face(Bold, 17, 30)); const double Kw = bNo ? -10. : FMath::Max(Q.X + 18., Q.Y + 5.), X = Cx - (Kw + 10. + M.X) * .5; if (!bNo) { Pen.Key(TEXT("E"), FVector2D(X, Y), 17, 1.f, 3); } Pen.Text(T, F, FVector2D(X + Kw + 10., Y - 1.), bNo ? FLinearColor(.66f, .65f, .61f) : Ink, 4); Y += 34.; }
		if (!K->HoldFor.IsEmpty()) { const FString T = (K->Tap.IsEmpty() ? TEXT("Hold E to ") : TEXT("Hold to ")) + K->HoldFor.Left(1).ToLower() + K->HoldFor.Mid(1); const FVector2D M = FPen::Measure(T, F2); Pen.Text(T, F2, FVector2D(Cx, Y), FLinearColor(.70f, .69f, .65f), 4, .5f); if (K->HoldA > 0.f) { Pen.Box(FVector2D(Cx - 60., Y + 28.), FVector2D(120., 5.), FLinearColor(0.f, 0.f, 0.f, .6f), 3); Pen.Box(FVector2D(Cx - 60., Y + 28.), FVector2D(120. * K->HoldA, 5.), Oxide * 1.2f, 4); } }
	}
	else if (!K->Pack) { Pen.Box(FVector2D(Size.X * .5 - 1.5, Size.Y * .5 - 1.5), FVector2D(3., 3.), Ink.CopyWithNewOpacity(.55f), 3); }
	if (K->NoteLeft > 0.f) { Pen.Text(K->Note, Face(Bold, 21), FVector2D(Mid, Line), Ink.CopyWithNewOpacity(FMath::Min(1.f, K->NoteLeft * 3.f)), 4, .5f); }
	return Layer + 12;
}

// ---------------------------------------------------------------- the open pack
namespace { constexpr double BoardW = 1360., BoardH = 648., CellS = 112., CellStep = 124.; }
FGeometry SMazePack::Board(const FGeometry& Geo, float Rise) { const FVector2D Size = FVector2D(Geo.GetLocalSize()); const double K = FMath::Min3(1., Size.X / (BoardW + 40.), Size.Y / (BoardH + 30.)); return Geo.MakeChild(FVector2D(BoardW, BoardH), FSlateLayoutTransform(float(K), FVector2D((Size.X - BoardW * K) * .5, (Size.Y - BoardH * K) * .5 + Rise))); }
FVector2D SMazePack::SlotAt(int32 I) { return I < AMazePack::Quick ? FVector2D(28. + I * CellStep, 508.) : FVector2D(28. + I % 4 * CellStep, 88. + (I / 4 - 1) * CellStep); }
void SMazePack::Construct(const FArguments& Args)
{
	Of = Args._Of; SetCanTick(false); ForceVolatile(true); const AMazePack* K = Of.Get(); Sel = AMazePack::Quick; for (int32 J = 0; K && J < AMazePack::Cells; ++J) { const int32 I = (J + AMazePack::Quick) % AMazePack::Cells; if (K->Has(I)) { Sel = I; break; } }
}
int32 SMazePack::Under(const FGeometry& Geo, const FPointerEvent& E) const { const FVector2D M = FVector2D(Board(Geo).AbsoluteToLocal(E.GetScreenSpacePosition())); for (int32 I = 0; I < AMazePack::Cells; ++I) { const FVector2D D = M - SlotAt(I); if (D.X > -6. && D.Y > -6. && D.X < CellS + 6. && D.Y < CellS + 6.) { return I; } } return -1; }
static bool Direct(EMazeItem It) { const EMazeKind K = Thing(It).Kind; return K == EMazeKind::Food || K == EMazeKind::Heal || K == EMazeKind::Vessel; }
void SMazePack::Go(AMazePack* K) { if (!K->Has(Sel)) { return; } if (Direct(K->Slots[Sel].Item)) { K->Use(Sel); } else { K->HoldFrom(Sel); } }
FReply SMazePack::OnMouseMove(const FGeometry& Geo, const FPointerEvent& E)
{
	AMazePack* K = Of.Get(); if (!K) { return FReply::Handled(); } Cur = FVector2D(Board(Geo).AbsoluteToLocal(E.GetScreenSpacePosition())); const int32 Was = Over; Over = Under(Geo, E);
	if (Down < 0) { const int32 At = CraftAt(Cur); if (At != CraftOver) { CraftOver = At; if (At >= 0) { K->Sfx(TEXT("SW_UI_Hover")); } } }
	if (Down >= 0 && !bDrag && FVector2D::Distance(Cur, From) > 7. && K->Has(Down)) { bDrag = true; MazePickNoise(K, K->Slots[Down].Item, nullptr, .6f); }
	if (Over >= 0 && Over != Was && Down < 0) { if (K->Has(Over) && Over != Sel) { K->Sfx(TEXT("SW_UI_Hover"), .5f, FMath::FRandRange(.95f, 1.05f)); } if (K->Has(Over)) { Sel = Over; } } return FReply::Handled();
}
/** The Nth thing a recipe needs. */
static FMazeNeed Needs(int32 R, int32 Nth) { if (R >= 0) { for (const FMazeNeed& N : MazeCraft::All()[R].Needs) { if (N.N && Nth-- == 0) { return N; } } } return FMazeNeed(); }
FReply SMazePack::OnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& E)
{
	AMazePack* K = Of.Get(); const int32 I = Under(Geo, E);
	if (K && I < 0 && E.GetEffectingButton() == EKeys::LeftMouseButton) { const int32 At = CraftAt(FVector2D(Board(Geo).AbsoluteToLocal(E.GetScreenSpacePosition()))); if (At >= 400) { const int32 R = MazeCraft::For(Needs(Recipe(), At - 400).What); if (R >= 0) { Turn(K, MazeCraft::All()[R].Page); Pick = MazeCraft::On(Page).Find(R); CraftOver = -1; K->Sfx(TEXT("SW_UI_Tick")); } } else if (At >= 300) { bCraft = !bCraft; CraftOver = -1; K->Sfx(TEXT("SW_UI_Tick")); } else if (At == 200) { Make(K); } else if (At >= 100) { Turn(K, At - 100); } else if (At >= 0) { Pick = At; K->Sfx(TEXT("SW_UI_Tick")); } }
	if (!K || I < 0) { return FReply::Handled(); }
	if (E.GetEffectingButton() == EKeys::RightMouseButton) { if (Down < 0) { Sel = I; Go(K); } }
	else if (E.GetEffectingButton() == EKeys::LeftMouseButton) { Sel = Down = I; bDrag = false; From = Cur = FVector2D(Board(Geo).AbsoluteToLocal(E.GetScreenSpacePosition())); return FReply::Handled().CaptureMouse(SharedThis(this)); } return FReply::Handled();
}
FReply SMazePack::OnMouseButtonDoubleClick(const FGeometry& Geo, const FPointerEvent& E) { AMazePack* K = Of.Get(); const int32 I = Under(Geo, E); if (K && I >= 0 && E.GetEffectingButton() == EKeys::LeftMouseButton) { Sel = I; Go(K); return FReply::Handled(); } return OnMouseButtonDown(Geo, E); }
FReply SMazePack::OnMouseButtonUp(const FGeometry& Geo, const FPointerEvent& E)
{
	AMazePack* K = Of.Get(); if (E.GetEffectingButton() != EKeys::LeftMouseButton || Down < 0) { return FReply::Handled(); } const int32 A = Down, B = Under(Geo, E); const bool bWas = bDrag; Down = -1; bDrag = false; if (K && bWas && B >= 0) { K->Move(A, B); Sel = B; } return FReply::Handled().ReleaseMouseCapture();
}
FReply SMazePack::OnKeyDown(const FGeometry& Geo, const FKeyEvent& Key)
{
	AMazePack* K = Of.Get(); const FKey Q = Key.GetKey(); if (!K) { return FReply::Handled(); }
	if (Q == EKeys::V) { if (UMazeVoice* Vo = UMazeVoice::Get(K)) { Vo->bMenuKey = true; } return FReply::Handled(); }
	if (Q == EKeys::C || Q == EKeys::Gamepad_FaceButton_Left) { if (!Key.IsRepeat()) { bCraft = !bCraft; K->Sfx(TEXT("SW_UI_Tick")); } return FReply::Handled(); }
	if (bCraft)
	{
		const int32 Num = MazeCraft::On(Page).Num(); int32 To = Pick; static const FKey Nm[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five }; for (int32 J = 0; J < MazeCraft::Pages; ++J) { if (Q == Nm[J]) { Turn(K, J); return FReply::Handled(); } }
		if (Q == EKeys::Tab || Q == EKeys::Gamepad_RightShoulder) { Turn(K, (Page + (Key.IsShiftDown() ? MazeCraft::Pages - 1 : 1)) % MazeCraft::Pages); return FReply::Handled(); } if (Q == EKeys::Gamepad_LeftShoulder) { Turn(K, (Page + MazeCraft::Pages - 1) % MazeCraft::Pages); return FReply::Handled(); }
		if (Q == EKeys::A || Q == EKeys::Left || Q == EKeys::Gamepad_DPad_Left) { --To; } else if (Q == EKeys::D || Q == EKeys::Right || Q == EKeys::Gamepad_DPad_Right) { ++To; } else if (Q == EKeys::W || Q == EKeys::Up || Q == EKeys::Gamepad_DPad_Up) { To -= 7; } else if (Q == EKeys::S || Q == EKeys::Down || Q == EKeys::Gamepad_DPad_Down) { To += 7; }
		if (To != Pick) { if (To >= 0 && To < Num) { Pick = To; K->Sfx(TEXT("SW_UI_Hover")); } return FReply::Handled(); } if (Q == EKeys::E || Q == EKeys::Enter || Q == EKeys::Gamepad_FaceButton_Bottom) { if (!Key.IsRepeat()) { Make(K); } return FReply::Handled(); }
	}
	int32 DX = 0, DY = 0; if (Q == EKeys::A || Q == EKeys::Left || Q == EKeys::Gamepad_DPad_Left) { DX = -1; } if (Q == EKeys::D || Q == EKeys::Right || Q == EKeys::Gamepad_DPad_Right) { DX = 1; } if (Q == EKeys::W || Q == EKeys::Up || Q == EKeys::Gamepad_DPad_Up) { DY = -1; } if (Q == EKeys::S || Q == EKeys::Down || Q == EKeys::Gamepad_DPad_Down) { DY = 1; }
	if (DX || DY) { int32 C = Sel % 4, R = Sel < AMazePack::Quick ? 3 : Sel / 4 - 1; C = (C + DX + 4) % 4; R = (R + DY + 4) % 4; Sel = R == 3 ? C : 4 + R * 4 + C; K->Sfx(TEXT("SW_UI_Hover"), .5f); return FReply::Handled(); }
	if (Key.IsRepeat()) { return FReply::Handled(); }
	if (Q == EKeys::Q || Q == EKeys::I || Q == EKeys::Escape || Q == EKeys::Gamepad_FaceButton_Right || Q == EKeys::Gamepad_Special_Left) { K->Shut(); }
	else if (Q == EKeys::E || Q == EKeys::Enter || Q == EKeys::Gamepad_FaceButton_Bottom) { Go(K); } else if (Q == EKeys::F) { K->HoldFrom(Sel); }
	else { static const FKey Num[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four }; for (int32 I = 0; I < AMazePack::Quick; ++I) { if (Q == Num[I] && K->Has(Sel)) { K->Move(Sel, I); Sel = I; break; } } } return FReply::Handled();
}
FReply SMazePack::OnKeyUp(const FGeometry& Geo, const FKeyEvent& Key) { if (Key.GetKey() == EKeys::V) { if (UMazeVoice* Vo = UMazeVoice::Get(Of.Get())) { Vo->bMenuKey = false; } } return FReply::Handled(); }
// ---------------------------------------------------------------- the crafting page
int32 SMazePack::Recipe() const { const TArray<int32> L = MazeCraft::On(Page); return L.IsValidIndex(Pick) ? L[Pick] : INDEX_NONE; }
void SMazePack::Turn(AMazePack* K, int32 To) { if (To == Page) { return; } Page = To; Pick = 0; CraftOver = -1; K->Sfx(TEXT("SW_UI_Tick")); }
void SMazePack::Make(AMazePack* K)
{
	const int32 R = Recipe(); if (R < 0) { return; } if (!K->CanCraft(R, false)) { K->Say(TEXT("You don't have everything yet")); K->Sfx(TEXT("SW_UI_Back")); return; }
	if (!K->CanCraft(R)) { K->Say(MazeCraft::All()[R].At == Craft_Fire ? TEXT("Get next to a lit campfire") : TEXT("Get next to a mortar")); K->Sfx(TEXT("SW_UI_Back")); return; } K->Sfx(*FString::Printf(TEXT("SW_It_Craft_%d"), FMath::RandRange(1, 2))); K->ServerCraft(uint8(R));
}
namespace
{
	FVector2D TabAt(int32 P) { return FVector2D(588. + P * 149.6, 78.); } FVector2D CellAt(int32 J) { return FVector2D(588. + J % 7 * 108., 134. + J / 7 * 106.); } const FVector2D TabS(141., 38.), CraftS(96., 96.), MakeAt(1152., 452.), MakeS(180., 62.), SwapAt(1040., 572.), SwapS(180., 44.);
	bool In(const FVector2D& M, const FVector2D& A, const FVector2D& S) { return M.X >= A.X && M.Y >= A.Y && M.X < A.X + S.X && M.Y < A.Y + S.Y; }
	void CraftButton(const FPen& Pen, const TCHAR* T, bool bOver) { if (bOver) { Pen.Round(SwapAt, SwapS, 12., Ink.CopyWithNewOpacity(.12f), 2); } const double W = Pen.Key(TEXT("C"), SwapAt + FVector2D(12., 8.), 16, 1.f, 3); Pen.Text(T, Face(Plain, 18), SwapAt + FVector2D(22. + W, 9.), Ink, 4); }
	/** The card beside the mouse: what a recipe needs, or where a thing comes from. */
	void CraftTip(const SMazePack& S, const AMazePack* K, const FPen& Pen)
	{
		const FLinearColor Soft(.62f, .61f, .57f), Good(.42f, .70f, .24f), Bad = Oxide * 1.35f; const int32 At = S.CraftOver; EMazeItem What = EMazeItem::None; TArray<FMazeNeed> Ns; FString Line1, Line2; FLinearColor LineC = Soft;
		const TArray<int32> L = MazeCraft::On(S.Page);
		if (At >= 0 && At < 100 && L.IsValidIndex(At)) { const FMazeCraft& X = MazeCraft::All()[L[At]]; What = X.Makes; for (const FMazeNeed& N : X.Needs) { if (N.N) { Ns.Add(N); } } if (X.At) { Line1 = X.At == Craft_Fire ? TEXT("Beside a lit campfire") : TEXT("Beside a mortar"); LineC = K->NearStation(X.At) ? Good : Bad; } }
		else if (At >= 400) { const FMazeNeed N = Needs(S.Recipe(), At - 400); What = N.What; const int32 Have = K->Have(What); Line1 = Have >= N.N ? FString::Printf(TEXT("You have %d, enough"), Have) : FString::Printf(TEXT("You have %d, %d more to find"), Have, N.N - Have); LineC = Have >= N.N ? Good : Bad; Line2 = MazeCraft::Where(What); }
		else if (At < 0 && S.Over >= 0 && !S.bDrag && K->Has(S.Over)) { What = K->Slots[S.Over].Item; Line1 = Thing(What).About[0]; Line2 = Thing(What).About[1]; }
		if (What == EMazeItem::None) { return; } const FString Nm = Thing(What).Name; double Wide = FMath::Max(FPen::Measure(Nm, Face(Stencil, 26)).X, FMath::Max(FPen::Measure(Line1, Face(Plain, 18)).X, FPen::Measure(Line2, Face(Plain, 18)).X)); TArray<FString> Nn; for (const FMazeNeed& N : Ns) { Nn.Add(FString(Thing(N.What).Name)); Wide = FMath::Max(Wide, 46. + FPen::Measure(Nn.Last(), Face(Bold, 18)).X + 90.); }
		const FVector2D Sz(Wide + 40., 60. + Ns.Num() * 46. + (Line1.IsEmpty() ? 0. : 30.) + (Line2.IsEmpty() ? 0. : 28.) + 8.); FVector2D P = S.Cur + FVector2D(26., 22.); if (P.X + Sz.X > 1352.) { P.X = S.Cur.X - Sz.X - 16.; } if (P.Y + Sz.Y > BoardH - 6.) { P.Y = FMath::Max(6., S.Cur.Y - Sz.Y - 14.); }
		Pen.Round(P, Sz, 16., FLinearColor(.012f, .012f, .011f, .985f), 11, Ink.CopyWithNewOpacity(.38f), 1.5f); double Y = P.Y + 12.; Pen.Text(Nm, Face(Stencil, 26), FVector2D(P.X + 20., Y), Ink, 13); Y += 46.;
		for (int32 J = 0; J < Ns.Num(); ++J) { const int32 Have = K->Have(Ns[J].What); const bool bOk = Have >= Ns[J].N; Pen.Box(FVector2D(P.X + 16., Y - 2.), FVector2D(42., 42.), FLinearColor::White, 12, Pic(FString(TEXT("_")) + Thing(Ns[J].What).Icon)); Pen.Text(Nn[J], Face(Bold, 18), FVector2D(P.X + 66., Y + 8.), bOk ? Ink : Soft, 13); Pen.Text(FString::Printf(TEXT("%d/%d"), FMath::Min(Have, 99), Ns[J].N), Face(Bold, 18), FVector2D(P.X + Sz.X - 20., Y + 8.), bOk ? Good : Bad, 13, 1.f); Y += 46.; }
		if (!Line1.IsEmpty()) { Pen.Text(Line1, Face(Plain, 18), FVector2D(P.X + 20., Y), LineC, 13); Y += 28.; } if (!Line2.IsEmpty()) { Pen.Text(Line2, Face(Plain, 18), FVector2D(P.X + 20., Y), Soft, 13); }
	}
	void CraftPage(const SMazePack& S, const AMazePack* K, const FPen& Pen)
	{
		const FLinearColor Soft(.62f, .61f, .57f), Good(.36f, .58f, .20f); Pen.Round(FVector2D(560., 0.), FVector2D(800., BoardH), 26., Soot.CopyWithNewOpacity(.84f), 1, Ink.CopyWithNewOpacity(.22f), 1.5f); Pen.Text(TEXT("CRAFTING"), Face(Stencil, 32), FVector2D(588., 24.), Ink, 2);
		if (K->NoteLeft > 0.f) { Pen.Text(K->Note, Face(Bold, 18), FVector2D(1332., 34.), Oxide * 1.3f, 3, 1.f); }
		for (int32 P = 0; P < MazeCraft::Pages; ++P)
		{
			const bool bOn = P == S.Page, bOver = S.CraftOver == 100 + P; int32 Can = 0; for (const int32 R : MazeCraft::On(P)) { Can += K->CanCraft(R, false); }
			Pen.Round(TabAt(P), TabS, 12., bOn ? Ink.CopyWithNewOpacity(.16f) : Ink.CopyWithNewOpacity(bOver ? .10f : .05f), 2, bOn ? Oxide * 1.25f : Ink.CopyWithNewOpacity(.16f), bOn ? 2.5f : 1.5f); Pen.Text(MazeCraft::Page(P), Face(Bold, 17), TabAt(P) + FVector2D(TabS.X * .5, 7.), bOn ? Ink : Soft, 3, .5f);
			if (Can) { Pen.Round(TabAt(P) + FVector2D(TabS.X - 13., 5.), FVector2D(8., 8.), 4., Good * 1.4f, 4); }
		}
		const TArray<int32> L = MazeCraft::On(S.Page);
		for (int32 J = 0; J < L.Num(); ++J)
		{
			const FMazeCraft& X = MazeCraft::All()[L[J]]; const bool bAll = K->CanCraft(L[J], false), bMark = J == S.Pick, bHov = J == S.CraftOver; const FVector2D At = CellAt(J);
			Pen.Round(At, CraftS, 16., Ink.CopyWithNewOpacity(bMark || bHov ? .15f : bAll ? .09f : .035f), 2, bMark ? Oxide * 1.25f : bAll ? Good : Ink.CopyWithNewOpacity(.13f), bMark ? 3.5f : bAll ? 2.f : 1.5f);
			Pen.Box(At + FVector2D(4., 4.), CraftS - FVector2D(8., 8.), FLinearColor(1.f, 1.f, 1.f, bAll ? 1.f : .34f), 3, Pic(FString(TEXT("_")) + Thing(X.Makes).Icon)); if (X.Many > 1) { Pen.Text(FString::Printf(TEXT("x%d"), X.Many), Face(Bold, 14), At + FVector2D(CraftS.X - 8., CraftS.Y - 24.), Ink.CopyWithNewOpacity(bAll ? 1.f : .5f), 4, 1.f); }
		}
		Pen.Box(FVector2D(588., 354.), FVector2D(744., 1.5), Ink.CopyWithNewOpacity(.16f), 2); const int32 R = S.Recipe();
		if (R >= 0)
		{
			const FMazeCraft& X = MazeCraft::All()[R]; const FMazeThing& Th = Thing(X.Makes); const bool bAll = K->CanCraft(R, false), bHere = K->NearStation(X.At), bGo = bAll && bHere;
			Pen.Round(FVector2D(588., 372.), FVector2D(178., 178.), 20., Ink.CopyWithNewOpacity(.07f), 2, Ink.CopyWithNewOpacity(.14f), 1.5f); Pen.Box(FVector2D(594., 378.), FVector2D(166., 166.), FLinearColor::White, 3, Pic(FString(TEXT("_")) + Th.Icon));
			FString Nm = Th.Name; if (X.Many > 1) { Nm += FString::Printf(TEXT(" x%d"), X.Many); } Pen.Text(Nm, Face(Stencil, 30), FVector2D(792., 370.), Ink, 3); Pen.Text(FString(Th.About[0]) + TEXT(" ") + Th.About[1], Face(Plain, 16), FVector2D(792., 415.), Soft, 3);
			double Nx = 792.; int32 Nth = 400; for (const FMazeNeed& N : X.Needs)
			{
				if (!N.N) { continue; } const int32 Have = K->Have(N.What); const bool bOk = Have >= N.N; Pen.Round(FVector2D(Nx, 444.), FVector2D(78., 78.), 14., Ink.CopyWithNewOpacity(S.CraftOver == Nth++ ? .2f : .06f), 2, bOk ? Good : Ink.CopyWithNewOpacity(.16f), bOk ? 2.f : 1.5f); Pen.Box(FVector2D(Nx + 4., 448.), FVector2D(70., 70.), FLinearColor(1.f, 1.f, 1.f, bOk ? 1.f : .5f), 3, Pic(FString(TEXT("_")) + Thing(N.What).Icon));
				Pen.Text(FString::Printf(TEXT("%d/%d"), FMath::Min(Have, 99), N.N), Face(Bold, 17), FVector2D(Nx + 39., 525.), bOk ? Ink : Oxide * 1.35f, 3, .5f); Nx += 88.;
			}
			const bool bOver = S.CraftOver == 200; Pen.Round(MakeAt, MakeS, 16., bGo ? Oxide * (bOver ? 1.3f : 1.f) : Ink.CopyWithNewOpacity(.06f), 2, bGo ? Ink.CopyWithNewOpacity(.35f) : Ink.CopyWithNewOpacity(.14f), 1.5f); Pen.Text(TEXT("MAKE"), Face(Stencil, 28), MakeAt + FVector2D(MakeS.X * .5, 11.), bGo ? Ink : Dim, 3, .5f);
			if (X.At) { Pen.Text(X.At == Craft_Fire ? TEXT("Needs a lit campfire") : TEXT("Needs a mortar"), Face(Plain, 16), MakeAt + FVector2D(MakeS.X * .5, 70.), bHere ? Good * 1.7f : Oxide * 1.35f, 3, .5f); }
		}
		Pen.Box(FVector2D(588., 560.), FVector2D(744., 1.5), Ink.CopyWithNewOpacity(.16f), 2); double W = 588.; auto Pair = [&](const TCHAR* Key, const TCHAR* T) { W += Pen.Key(Key, FVector2D(W, 580.), 16, 1.f, 3) + 10.; W += Pen.Text(T, Face(Plain, 18), FVector2D(W, 581.), Ink, 4).X + 26.; }; Pair(TEXT("E"), TEXT("Make")); Pair(TEXT("TAB"), TEXT("Next page")); CraftButton(Pen, TEXT("Your things"), S.CraftOver == 300);
		const double Cx = 1332. - FPen::Measure(TEXT("Close"), Face(Plain, 18)).X; Pen.Text(TEXT("Close"), Face(Plain, 18), FVector2D(Cx, 581.), Ink, 4); const FVector2D Q = FPen::Measure(TEXT("Q"), Face(Bold, 16, 30)); Pen.Key(TEXT("Q"), FVector2D(Cx - 10. - FMath::Max(Q.X + 18., Q.Y + 5.), 580.), 16, 1.f, 3); CraftTip(S, K, Pen);
	}
}
int32 SMazePack::CraftAt(const FVector2D& M) const
{
	if (In(M, SwapAt, SwapS)) { return 300; } if (!bCraft) { return -1; } if (In(M, MakeAt, MakeS)) { return 200; } for (int32 P = 0; P < MazeCraft::Pages; ++P) { if (In(M, TabAt(P), TabS)) { return 100 + P; } }
	const int32 Num = MazeCraft::On(Page).Num(); for (int32 J = 0; J < Num; ++J) { if (In(M, CellAt(J), CraftS)) { return J; } } for (int32 J = 0; Needs(Recipe(), J).N; ++J) { if (In(M, FVector2D(792. + J * 88., 444.), FVector2D(78., 104.))) { return 400 + J; } } return -1;
}
int32 SMazePack::OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const AMazePack* K = Of.Get(); if (!K) { return Layer; } const float A = FMath::SmoothStep(0.f, 1.f, K->OpenA); const FLinearColor Soft(.62f, .61f, .57f);
	// Dark enough to read on, open enough round the edges to see what is coming.
	FPen{ Geo, Out, Layer, A }.Box(FVector2D::ZeroVector, FVector2D(Geo.GetLocalSize()), FLinearColor(.003f, .003f, .0025f, .50f), 0);
	const FGeometry G = Board(Geo, (1.f - A) * 16.f); const FPen Pen{ G, Out, Layer, A }; auto Panel = [&](double X, double Y, double W, double H) { Pen.Round(FVector2D(X, Y), FVector2D(W, H), 26., Soot.CopyWithNewOpacity(.84f), 1, Ink.CopyWithNewOpacity(.22f), 1.5f); };
	// Left: what is carried, and the four quick slots under a line, the same four as on the screen.
	Panel(0., 0., 540., BoardH); int32 Full = 0; for (int32 I = 0; I < AMazePack::Cells; ++I) { Full += K->Has(I); }
	Pen.Text(TEXT("PACK"), Face(Stencil, 32), FVector2D(28., 24.), Ink, 2); Pen.Text(FString::Printf(TEXT("%d of %d"), Full, AMazePack::Cells), Face(Plain, 18), FVector2D(512., 36.), Soft, 2, 1.f); Pen.Box(FVector2D(28., 477.), FVector2D(484., 1.5), Ink.CopyWithNewOpacity(.16f), 2);
	const int32 Mark = bDrag ? Over : Sel;
	for (int32 I = 0; I < AMazePack::Cells; ++I)
	{
		const FVector2D At = SlotAt(I); const bool bIn = K->Has(I), bMark = I == Mark; Pen.Round(At, FVector2D(CellS, CellS), 18., Ink.CopyWithNewOpacity(bMark ? .15f : I == Over ? .13f : bIn ? .08f : .035f), 2, bMark ? Oxide * 1.25f : Ink.CopyWithNewOpacity(bIn ? .26f : .13f), bMark ? 3.5f : 1.5f);
		Pen.Item(K, I, At, CellS, bDrag && I == Down ? .25f : 1.f, 3); if (I < AMazePack::Quick) { Pen.Text(FString::FromInt(I + 1), Face(Bold, 14), At + FVector2D(13., 9.), Ink.CopyWithNewOpacity(bIn ? .95f : .45f), 6); }
	}
	if (bCraft) { CraftPage(*this, K, Pen); if (bDrag && K->Has(Down)) { const double S = 132.; Pen.Box(Cur - FVector2D(S * .5, S * .55), FVector2D(S, S), FLinearColor::White, 10, Pic(FString(TEXT("_")) + Thing(K->Slots[Down].Item).Icon)); } return Layer + 14; }
	// Right, on top: how you are, and what the chosen thing would do about it.
	const bool bHas = K->Has(Sel); const FMazeThing& Th = Thing(bHas ? K->Slots[Sel].Item : EMazeItem::None); const bool bHelps = K->Helps(Sel); Panel(560., 0., 800., 128.);
	for (int32 V = 0; V < AMazePack::Vitals; ++V)
	{
		const double X = 588. + V * 258., W = 228.; const float Now = K->Shown[V], Plus = bHelps ? FMath::Min(Th.Gives[V] / 100.f, 1.f - Now) : 0.f; const FLinearColor C = Tint(V, Now); Pen.Badge(V, FVector2D(X, 26.), 34., Now, C, 2); Pen.Text(VitalName[V], Face(Plain, 19), FVector2D(X + 44., 29.), Ink, 3);
		const FVector2D N = Pen.Text(FString::FromInt(FMath::CeilToInt(Now * 100.f - .01f)), Face(Bold, 21), FVector2D(X + W, 27.), Ink, 3, 1.f); if (Plus >= .01f) { Pen.Text(FString::Printf(TEXT("+%d"), FMath::RoundToInt(Plus * 100.f)), Face(Bold, 21), FVector2D(X + W - N.X - 10., 27.), C, 3, 1.f); }
		Pen.Gauge(FVector2D(X, 78.), W, 18., Now, K->Trail[V], Plus, C, 2);
	}
	// Right, under it: the chosen thing.
	Panel(560., 148., 800., 500.);
	if (bHas)
	{
		Pen.Round(FVector2D(588., 176.), FVector2D(340., 340.), 22., Ink.CopyWithNewOpacity(.07f), 2, Ink.CopyWithNewOpacity(.14f), 1.5f); Pen.Box(FVector2D(598., 186.), FVector2D(320., 320.), FLinearColor::White, 3, Pic(FString(TEXT("_")) + Th.Icon));
		const double X = 960., Wide = 372.; int32 Pt = 40; while (Pt > 22 && FPen::Measure(Th.Name, Face(Stencil, Pt)).X > Wide) { Pt -= 2; } const FString Nm = Th.Name; double Y = 180.; Y += Pen.Text(Nm, Face(Stencil, Pt), FVector2D(X, Y), Ink, 3).Y + 6.;
		FString Much; if (Th.Stack > 1) { Much = FString::Printf(TEXT("%d of %d in this space"), K->Slots[Sel].Many, Th.Stack); } else if (Th.Left) { Much = FString::Printf(TEXT("%d of %d drinks left"), K->Slots[Sel].Left, Th.Left); } if (Sel == K->Held) { Much += Much.IsEmpty() ? TEXT("In your hand") : TEXT(", in your hand"); } if (!Much.IsEmpty()) { Pen.Text(Much, Face(Bold, 17), FVector2D(X, Y), Oxide * 1.25f, 3); Y += 38.; }
		for (const TCHAR* T : Th.About) { if (*T) { Pen.Text(T, Face(Plain, 18), FVector2D(X, Y), Soft, 3); Y += 28.; } }
		const bool bDirect = Direct(K->Slots[Sel].Item); double W = 588.; auto Pair = [&](const TCHAR* Key, const FString& T) { W += Pen.Key(Key, FVector2D(W, 580.), 16, 1.f, 3) + 10.; W += Pen.Text(T, Face(Plain, 18), FVector2D(W, 581.), Ink, 4).X + 26.; };
		if (bDirect && bHelps) { Pair(TEXT("E"), Th.Verb); } Pair(bDirect ? TEXT("F") : TEXT("E"), TEXT("Hold")); Pair(TEXT("DRAG"), TEXT("Move"));
		if (bDirect && !bHelps) { const TCHAR* No = Th.Left && !K->Slots[Sel].Left ? TEXT("Empty") : nullptr; for (int32 V = 0; V < AMazePack::Vitals && !No; ++V) { if (Th.Gives[V] >= 9.f) { No = VitalFull[V]; } } if (No) { Pen.Text(No, Face(Plain, 18), FVector2D(W, 581.), Dim, 3); } }
	}
	else { Pen.Text(Full ? TEXT("Nothing in this space") : TEXT("You're not carrying anything"), Face(Plain, 20), FVector2D(960., 350.), Soft, 3, .5f); }
	Pen.Box(FVector2D(588., 548.), FVector2D(744., 1.5), Ink.CopyWithNewOpacity(.16f), 2);
	{ const double Cx = 1332. - FPen::Measure(TEXT("Close"), Face(Plain, 18)).X; Pen.Text(TEXT("Close"), Face(Plain, 18), FVector2D(Cx, 581.), Ink, 4); const FVector2D Q = FPen::Measure(TEXT("Q"), Face(Bold, 16, 30)); Pen.Key(TEXT("Q"), FVector2D(Cx - 10. - FMath::Max(Q.X + 18., Q.Y + 5.), 580.), 16, 1.f, 3); }
	CraftButton(Pen, TEXT("Crafting"), CraftOver == 300);
	if (bDrag && K->Has(Down)) { const double S = 132.; Pen.Box(Cur - FVector2D(S * .5, S * .55), FVector2D(S, S), FLinearColor::White, 10, Pic(FString(TEXT("_")) + Thing(K->Slots[Down].Item).Icon)); }
	return Layer + 14;
}

// ---------------------------------------------------------------- automated check
bool UMazeVitalsTest::ShouldCreateSubsystem(UObject* Outer) const
{
#if !UE_BUILD_SHIPPING
	return FString(FCommandLine::Get()).Contains(TEXT("-MazeVitals")) || FString(FCommandLine::Get()).Contains(TEXT("-MazeThings")) || FString(FCommandLine::Get()).Contains(TEXT("-MazeCarry")) || FString(FCommandLine::Get()).Contains(TEXT("-MazeCraft")) || FString(FCommandLine::Get()).Contains(TEXT("-MazeMix"));
#else
	return false;
#endif
}
void UMazeVitalsTest::Check(const TCHAR* What, bool bOk, const FString& More) { Fails += !bOk; UE_LOG(LogMazeVitals, Display, TEXT("VITALS %s %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), What, *More); }
void UMazeVitalsTest::Shot(const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/vitals_") + Name + TEXT(".png"), true, false); }
/** In the open pack keys go to the widget, otherwise to the game, the same as for a player. */
void UMazeVitalsTest::Tap(const FKey& K)
{
	AMazePlayerController* P = Cast<AMazePlayerController>(GetWorld()->GetFirstPlayerController()); AMazePack* B = AMazePack::Of(P); if (!B) { return; }
	if (B->IsOpen()) { B->Pack->OnKeyDown(B->Pack->GetCachedGeometry(), FKeyEvent(K, FModifierKeysState(), 0, false, 0, 0)); } else { P->InputKey(FInputKeyEventArgs::CreateSimulated(K, IE_Pressed, 1.f)); P->InputKey(FInputKeyEventArgs::CreateSimulated(K, IE_Released, 0.f)); }
}
void UMazeVitalsTest::Mouse(AMazePack* K, int32 From, int32 To)
{
	const FGeometry G = K->Pack->GetCachedGeometry(), Bd = SMazePack::Board(G); auto At = [&](int32 I) { return FVector2D(Bd.LocalToAbsolute(SMazePack::SlotAt(I) + FVector2D(54., 54.))); }; TSet<FKey> D; D.Add(EKeys::LeftMouseButton);
	auto E = [&](FVector2D A, const FKey& B) { return FPointerEvent(0, A, A, D, B, 0.f, FModifierKeysState()); }; K->Pack->OnMouseButtonDown(G, E(At(From), EKeys::LeftMouseButton)); K->Pack->OnMouseMove(G, E(At(To), EKeys::Invalid)); if (!bShot) { K->Pack->OnMouseButtonUp(G, E(At(To), EKeys::LeftMouseButton)); }
}
void UMazeVitalsTest::Tick(float Dt) { Super::Tick(Dt); T += Dt; if (FString(FCommandLine::Get()).Contains(TEXT("-MazeMix"))) { Mixing(); } else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeCraft"))) { Crafting(); } else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeVitalsNet="))) { Net(); } else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeCarry"))) { Carry(); } else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeThings"))) { Things(); } else { Solo(); } }
void UMazeVitalsTest::Solo()
{
#if !UE_BUILD_SHIPPING
	AMazePlayerController* P = Cast<AMazePlayerController>(GetWorld()->GetFirstPlayerController()); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); AMazePack* K = AMazePack::Of(P); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; if (!GM || !C) { return; }
	auto Next = [&] { ++Step; T = 0.f; bShot = false; }; auto Snap = [&](const TCHAR* N, float When) { if (!bShot && T > When) { bShot = true; Shot(N); } }; auto Is = [&](int32 I, EMazeItem It, int32 N) { return K->Slots[I].Many == N && (!N || K->Slots[I].Item == It); };
	switch (Step)
	{
	case 0: if (P->Screen == EMazeScreen::Main && T > 8.f) { Check(TEXT("everyone_has_a_pack"), K != nullptr); if (!K) { P->ConsoleCommand(TEXT("quit")); Next(); Step = 99; return; } Check(TEXT("hidden_on_menu"), K->ShowA <= 0.f); GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); Next(); } break;
	case 1: Snap(TEXT("01_start"), 7.f); if (T > 8.f) { Check(TEXT("shown_in_run"), K->ShowA > .9f); { int32 Had = 0; for (int32 J = 0; J < AMazePack::Cells; ++J) { Had += K->Has(J); } Check(TEXT("starts_with_nothing"), Had == 0, FString::FromInt(Had)); } K->Kit(); Check(TEXT("starter_kit"), Is(0, EMazeItem::Water, 2) && Is(1, EMazeItem::Beans, 1) && Is(2, EMazeItem::Bandage, 1) && Is(4, EMazeItem::Oats, 2)); Check(TEXT("wearing_down"), K->Vital[2] < 100.f && K->Vital[2] < K->Vital[1], FString::Printf(TEXT("%.2f %.2f"), K->Vital[1], K->Vital[2])); K->Vital[1] = K->Vital[2] = 99.f; Tap(EKeys::Two); Next(); } break;
	case 2: if (!bShot && T > .9f) { bShot = true; Tap(EKeys::LeftMouseButton); } if (T > 1.5f) { Check(TEXT("wont_waste_food"), Is(1, EMazeItem::Beans, 1) && K->NoteLeft > 0.f, K->Note); K->Vital[1] = 62.f; K->Vital[2] = 40.f; AMazePack::Hurt(P, 45.f); Next(); } break;
	case 3: Snap(TEXT("02_hurt"), .35f); if (T > 1.5f) { Check(TEXT("hurt"), FMath::IsNearlyEqual(K->Vital[0], 55.f, 1.f), FString::SanitizeFloat(K->Vital[0])); Tap(EKeys::Three); Next(); } break;
	case 4: if (!bShot && T > .9f) { bShot = true; Tap(EKeys::LeftMouseButton); } if (T > 2.2f) { Check(TEXT("quick_key_heals"), Is(2, EMazeItem::None, 0) && K->Vital[0] > 79.f, FString::SanitizeFloat(K->Vital[0])); Check(TEXT("give"), AMazePack::Give(P, EMazeItem::Medkit) == 0 && AMazePack::Give(P, EMazeItem::Water, 5) == 0 && Is(0, EMazeItem::Water, 3)); K->Vital[1] = 18.f; Next(); } break;
	case 5: Snap(TEXT("03_low"), 1.6f); if (T > 2.4f) { Tap(EKeys::Q); Next(); } break;
	case 6: Snap(TEXT("04_pack"), 1.f); if (T > 1.6f) { Check(TEXT("opens"), K->IsOpen() && P->bShowMouseCursor); K->Pack->Sel = 1; Next(); } break;
	case 7: Snap(TEXT("05_pack_beans"), .5f); if (T > 1.f) { const float W = K->Vital[1]; Tap(EKeys::E); Check(TEXT("eat_in_the_pack"), K->Vital[1] > W + 45.f && Is(1, EMazeItem::None, 0)); Next(); } break;
	case 8: if (T > .4f) { Mouse(K, 4, 1); Check(TEXT("drag"), Is(1, EMazeItem::Oats, 2) && Is(4, EMazeItem::None, 0)); const FMazeStack A = K->Slots[0]; Mouse(K, 0, 1); Check(TEXT("drag_swaps"), Is(0, EMazeItem::Oats, 2) && Is(1, EMazeItem::Water, 3)); Mouse(K, 1, 1); Check(TEXT("drop_back_is_nothing"), Is(1, EMazeItem::Water, 3)); bShot = true; Mouse(K, 1, 9); Next(); bShot = false; } break;
	case 9: Snap(TEXT("06_drag"), .3f); if (T > .8f) { bShot = false; Mouse(K, 1, 9); Check(TEXT("drop"), Is(9, EMazeItem::Water, 3)); Tap(EKeys::Q); Next(); } break;
	case 10: if (T > .4f) { Check(TEXT("shuts"), !K->IsOpen() && !P->bShowMouseCursor && P->Screen == EMazeScreen::None); K->Harm(500.f, AMazePack::Hurts, false); Check(TEXT("pits_never_kill"), K->Vital[0] == 1.f && !P->Me()->bOut); K->Vital[1] = K->Vital[2] = 0.f; K->Vital[0] = 50.f; Next(); } break;
	case 11: Snap(TEXT("07_starving"), 1.2f); if (T > 6.f) { Check(TEXT("starving_is_slow"), !P->Me()->bOut && K->Vital[0] < 49.f && K->Vital[0] > 46.f, FString::SanitizeFloat(K->Vital[0])); Tap(EKeys::Q); Next(); } break;
	case 12: if (T > .4f) { Check(TEXT("open_again"), K->IsOpen()); K->Vital[0] = .01f; Next(); } break;
	case 13: Snap(TEXT("08_over"), .6f); if (T > 1.4f) { Check(TEXT("but_kills_in_the_end"), K->Cause == AMazePack::Parched && P->Me()->bOut && P->Screen == EMazeScreen::Won && !K->IsOpen() && P->bShowMouseCursor); P->Play(); Next(); } break;
	case 14: Snap(TEXT("09_quiet"), 17.f); if (T > 18.f) { Check(TEXT("new_run_is_fresh"), !K->Cause && K->Vital[0] > 99.f && K->Vital[1] > 97.f && Is(0, EMazeItem::None, 0) && Is(9, EMazeItem::None, 0) && K->ShowA > .9f); UE_LOG(LogMazeVitals, Display, TEXT("VITALS DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Next(); } break;
	}
#endif
}
/** -MazeCraft: starts with nothing, makes things with real keys and clicks, grows wheat and bakes bread. */
void UMazeVitalsTest::Crafting()
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazePack* K = AMazePack::Of(P); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; if (!GM || !C || !K) { return; }
	auto Next = [&] { ++Step; T = 0.f; bShot = false; }; auto Snap = [&](const FString& N, float When) { if (!bShot && T > When) { bShot = true; Shot(*N); } }; auto Bare = [&] { for (FMazeStack& S : K->Slots) { S = FMazeStack(); } K->Held = -1; }; using I = EMazeItem; static AMazeLoot* Ob = nullptr; static int32 Pg = 0; K->Vital[2] = FMath::Max(K->Vital[2], 50.f);
	auto Find = [&](I X) { int32 R = -1; for (int32 J = 0; J < MazeCraft::All().Num(); ++J) { if (MazeCraft::All()[J].Makes == X) { R = J; } } return R; }; auto Aim = [&](I X) { const int32 R = Find(X); K->Pack->Page = MazeCraft::All()[R].Page; K->Pack->Pick = MazeCraft::On(K->Pack->Page).Find(R); };
	auto Hover = [&](FVector2D At) { const FGeometry G = K->Pack->GetCachedGeometry(), Bd = SMazePack::Board(G); const FVector2D A = FVector2D(Bd.LocalToAbsolute(At)); K->Pack->OnMouseMove(G, FPointerEvent(0, A, A, TSet<FKey>(), EKeys::Invalid, 0.f, FModifierKeysState())); };
	auto Click = [&](FVector2D At) { const FGeometry G = K->Pack->GetCachedGeometry(), Bd = SMazePack::Board(G); const FVector2D A = FVector2D(Bd.LocalToAbsolute(At)); TSet<FKey> D; D.Add(EKeys::LeftMouseButton); const FPointerEvent E(0, A, A, D, EKeys::LeftMouseButton, 0.f, FModifierKeysState()); K->Pack->OnMouseMove(G, E); K->Pack->OnMouseButtonDown(G, E); K->Pack->OnMouseButtonUp(G, E); };
	switch (Step)
	{
	case 0: if (P->Screen == EMazeScreen::Main && T > 8.f) { GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); Next(); } break;
	case 1: Snap(TEXT("c_start"), 11.f); if (T > 12.f) { int32 Had = 0, Sd = 0; for (int32 J = 0; J < AMazePack::Cells; ++J) { Had += K->Has(J); } for (TActorIterator<AMazeLoot> L(W); L; ++L) { Sd += L->Item >= I::SeedsWheat && L->Item <= I::SeedsCorn; } Check(TEXT("starts_with_nothing"), Had == 0, FString::FromInt(Had)); Check(TEXT("seeds_lie_around"), Sd > 30, FString::FromInt(Sd)); auto Natural = [](EMazeItem X) { return X == EMazeItem::Stick || X == EMazeItem::Rock_Small || X == EMazeItem::GrassTuft || X == EMazeItem::Wildflowers || X == EMazeItem::Rock_Large || X == EMazeItem::LogLong || X == EMazeItem::LogShort || X == EMazeItem::TreeDead || (X >= EMazeItem::SeedsWheat && X <= EMazeItem::SeedsCorn); }; FString Made; for (TActorIterator<AMazeLoot> L(W); L; ++L) { if (!Natural(L->Item)) { Made += FString(Thing(L->Item).Name) + TEXT(", "); } } Check(TEXT("nothing_ready_made_out_there"), Made.IsEmpty(), Made);
		// From what lies about, can every single recipe be reached?
		TSet<I> Got; for (int32 J = 1; J < int32(I::Count); ++J) { if (Natural(I(J))) { Got.Add(I(J)); } } for (const I X : { I::Wheat, I::Carrot, I::Cabbage, I::Tomato, I::Pumpkin, I::CornCob }) { Got.Add(X); } for (int32 Turn = 0; Turn < 12; ++Turn) { if (Got.Contains(I::HandSaw)) { Got.Add(I::Plank); } if (Got.Contains(I::WaterPump)) { Got.Add(I::Water); } for (const FMazeCraft& X : MazeCraft::All()) { bool bCan = true; for (const FMazeNeed& N : X.Needs) { bCan &= !N.N || Got.Contains(N.What); } if (X.At == Craft_Fire) { bCan &= Got.Contains(I::Campfire); } if (X.At == Craft_Mortar) { bCan &= Got.Contains(I::MortarAndPestle); } if (bCan) { Got.Add(X.Makes); } } } FString Cant; for (const FMazeCraft& X : MazeCraft::All()) { if (!Got.Contains(X.Makes)) { Cant += FString(Thing(X.Makes).Name) + TEXT(", "); } } Check(TEXT("all_can_be_made_from_nothing"), Cant.IsEmpty(), Cant); int32 Bad = 0; for (const FMazeCraft& X : MazeCraft::All()) { Bad += !MazeMesh(X.Makes); int32 Kinds = 0; for (const FMazeNeed& N : X.Needs) { Kinds += N.N > 0; Bad += N.N > Thing(N.What).Stack * 2; } Bad += !Kinds; } Check(TEXT("every_recipe_is_sound"), Bad == 0, FString::FromInt(Bad)); Tap(EKeys::C); Next(); } break;
	case 2: Snap(TEXT("c_empty"), 1.f); if (T > 1.5f) { Check(TEXT("c_opens_crafting"), K->IsOpen() && K->Pack->bCraft); Aim(I::Hatchet); Tap(EKeys::E); Check(TEXT("nothing_for_nothing"), !K->Count(I::Hatchet) && K->NoteLeft > 0.f, K->Note); AMazePack::Give(P, I::Stick, 8); AMazePack::Give(P, I::Rock_Small, 6); AMazePack::Give(P, I::GrassTuft, 8); AMazePack::Give(P, I::Plank, 6); Next(); } break;
	case 3: Snap(TEXT("c_tools"), .6f); if (T > 1.f) { Tap(EKeys::E); Check(TEXT("made_a_hatchet"), K->Count(I::Hatchet) == 1 && K->Count(I::Stick) == 6 && K->Count(I::Rock_Small) == 5); Aim(I::Hoe); Hover(CellAt(6) + FVector2D(40., 40.)); Check(TEXT("hover_does_not_change_the_choice"), K->Pack->CraftOver == 6 && K->Pack->Pick == 4); Click(FVector2D(1240., 480.)); Check(TEXT("made_a_hoe_by_mouse"), K->Count(I::Hoe) == 1 && K->Count(I::Stick) == 3 && K->Count(I::Rock_Small) == 4); Click(FVector2D(588. + 149.6 + 60., 96.)); Check(TEXT("tab_by_mouse"), K->Pack->Page == 1); Pg = 1; Next(); } break;
	case 4: Snap(FString::Printf(TEXT("c_page%d"), Pg), .6f); if (T > .9f) { if (Pg < 4) { Tap(EKeys::Tab); ++Pg; T = 0.f; bShot = false; Check(TEXT("tab_key"), K->Pack->Page == Pg); } else { Bare(); AMazePack::Give(P, I::Wheat, 3); AMazePack::Give(P, I::Waterskin, 1, 1); Aim(I::Bread); Tap(EKeys::E); Check(TEXT("no_bread_without_fire"), !K->Count(I::Bread) && K->Count(I::Wheat) == 3, K->Note); const FVector At = C->GetActorLocation() + C->GetActorForwardVector() * 190.f; Ob = AMazeLoot::Put(W, I::Campfire, AMazeFloor::On(W, At), 0.f, false, 0.f, 0, true); Next(); } } break;
	case 5: Snap(TEXT("c_bread"), .6f); if (T > 1.f) { Tap(EKeys::E); Check(TEXT("baked_bread"), K->Count(I::Bread) == 1 && !K->Count(I::Wheat) && !K->Have(I::Water)); Tap(EKeys::C); Check(TEXT("back_to_your_things"), K->IsOpen() && !K->Pack->bCraft); K->Pack->Sel = 4; Next(); } break;
	case 6: Snap(TEXT("c_things"), .5f); if (T > .9f) { K->Vital[1] = 20.f; for (int32 J = 0; J < AMazePack::Cells; ++J) { if (K->Slots[J].Item == I::Bread) { K->Use(J); } } Check(TEXT("bread_feeds_you"), K->Vital[1] > 75.f, FString::SanitizeFloat(K->Vital[1])); Tap(EKeys::Q); if (Ob) { Ob->Destroy(); } Bare(); K->Slots[0].Item = I::Hoe; K->Slots[0].Many = 1; K->Held = 0; P->SetControlRotation(FRotator(-48.f, P->GetControlRotation().Yaw, 0.f)); Next(); } break;
	case 7: if (T > 1.2f && !bShot) { bShot = true; Tap(EKeys::LeftMouseButton); } if (T > 2.6f) { Ob = nullptr; for (TActorIterator<AMazeLoot> L(W); L; ++L) { if (L->Item == I::SoilRow && FVector::Dist(L->GetActorLocation(), C->GetActorLocation()) < 400.f) { Ob = *L; } } Check(TEXT("hoe_digs_a_row"), Ob != nullptr); if (!Ob) { Ob = AMazeLoot::Put(W, I::SoilRow, AMazeFloor::On(W, C->GetActorLocation() + C->GetActorForwardVector() * 150.f), 0.f); } Bare(); K->Slots[0].Item = I::SeedsWheat; K->Slots[0].Many = 3; K->Held = 0; Next(); } break;
	case 8: if (T > .8f && !bShot) { bShot = true; FString A, B; Ob->Prompt(K, A, B); Check(TEXT("offers_to_plant"), A.Contains(TEXT("wheat seeds")), A); K->ServerAct(Ob, false); K->ServerAct(Ob, false); } if (T > 1.6f) { int32 N = 0; for (TActorIterator<AMazeLoot> L(W); L; ++L) { if (L->Item == I::WheatPatch && L->Growing()) { ++N; L->GrowFor = 2.5f; } } Check(TEXT("planted_wheat"), N == 2 && K->Count(I::SeedsWheat) == 1, FString::FromInt(N)); Shot(TEXT("c_planted")); Next(); } break;
	case 9: if (T > 4.f) { AMazeLoot* Wp = nullptr; for (TActorIterator<AMazeLoot> L(W); L; ++L) { if (L->Item == I::WheatPatch && FVector::Dist(L->GetActorLocation(), C->GetActorLocation()) < 400.f) { Wp = *L; } } Check(TEXT("it_grew"), Wp && !Wp->Growing()); Shot(TEXT("c_grown")); if (Wp) { K->ServerAct(Wp, false); } Check(TEXT("harvested"), K->Count(I::Wheat) == 2, FString::FromInt(K->Count(I::Wheat))); Next(); } break;
	case 10: if (T > 1.f) { Bare(); AMazePack::Give(P, I::Bread); AMazePack::Give(P, I::Stew); AMazePack::Give(P, I::Wheat, 2); AMazePack::Give(P, I::SeedsTomato, 2); P->SetControlRotation(FRotator(-4.f, P->GetControlRotation().Yaw, 0.f)); Pg = 0; Next(); } break;
	case 11: { static const I In[] = { I::Bread, I::Stew, I::Wheat, I::SeedsTomato }; for (int32 J = 0; J < AMazePack::Cells; ++J) { if (K->Slots[J].Item == In[Pg] && K->Has(J)) { K->Held = int8(J); } } Snap(FString::Printf(TEXT("c_hand%d"), Pg), 1.1f); if (T > 1.4f) { Check(TEXT("in_the_hand"), K->Hands && K->Hands->Showing() == In[Pg], Thing(In[Pg]).Name); if (++Pg > 3) { Bare(); AMazePack::Give(P, I::Stick, 1); Tap(EKeys::C); Pg = 0; Next(); } else { T = 0.f; bShot = false; } } } break;
	case 12: { if (!K->Pack) { if (T > 3.f) { Check(TEXT("crafting_opens_again"), false); Next(); } break; } if (T > .4f && T < .6f) { Hover(Pg == 0 ? CellAt(7) + FVector2D(50., 50.) : Pg == 1 ? FVector2D(800. + 88., 470.) : CellAt(1) + FVector2D(50., 50.)); } Snap(FString::Printf(TEXT("c_tip%d"), Pg), .9f); if (T > 1.2f) { if (Pg == 0) { Check(TEXT("hover_recipe"), K->Pack->CraftOver == 7, FString::FromInt(K->Pack->CraftOver)); } if (Pg == 1) { Check(TEXT("hover_component"), K->Pack->CraftOver == 401, FString::FromInt(K->Pack->CraftOver)); K->Pack->Page = 0; K->Pack->Pick = 7; Click(FVector2D(800. + 176., 470.)); Check(TEXT("click_component_shows_recipe"), MazeCraft::All()[K->Pack->Recipe()].Makes == I::RopeCoil); K->Pack->Page = 3; K->Pack->Pick = 0; } if (++Pg > 2) { Tap(EKeys::Q); Pg = 0; Next(); } else { T = 0.f; bShot = false; } } } break;
	case 13: { const I In[] = { I::Stick, I::Rock_Small, I::GrassTuft, I::LogShort }; if (T > .3f && T < .5f) { AMazeLoot* B = nullptr; float Dm = 1.e9f; for (TActorIterator<AMazeLoot> L(W); L; ++L) { const float X = FVector::Dist2D(L->GetActorLocation(), C->GetActorLocation()); if (L->Item == In[Pg] && L->bWildThing && X < Dm) { Dm = X; B = *L; } } if (B) { UE_LOG(LogMazeVitals, Display, TEXT("nearest %s %.0f cm"), Thing(In[Pg]).Name, Dm); const FVector A = B->GetActorLocation() + FVector(330.f, 0.f, 0.f); C->SetActorLocation(FVector(A.X, A.Y, 95.f + AMazeFloor::At(W, A)), false, nullptr, ETeleportType::TeleportPhysics); P->SetControlRotation((B->GetActorLocation() - C->Camera->GetComponentLocation()).Rotation() + FRotator(9.f, 0.f, 0.f)); T = .5f; } } Snap(FString::Printf(TEXT("c_wild%d"), Pg), 1.6f); if (T > 2.f) { if (++Pg > 3) { AMazeGameMode::bTestDoors = true; GM->bJanitor = true; Pg = 0; Next(); } else { T = 0.f; bShot = false; } } } break;
	// Dusk, night and morning at the big doors, from inside the field.
	case 14: { static const float At[] = { 12.f, 17.f, 18.f, 23.f, 7.f }; AMazeSky::ForceHour = At[FMath::Min(Pg, 4)]; AMazeGameState* G = GM->GS(); K->Vital[0] = 100.f; if (Pg == 0 && T < .2f) { AMazeMover* M = nullptr; for (AMazeMover* X : G->Movers) { if (X && X->Kind == EMazeMoverKind::Door && X->Yard() && X->bLead) { M = X; } } if (M) { const FVector In2 = -M->LocA.GetSafeNormal2D(), A = M->LocA + (FMath::Abs(In2.X) > .7f ? FVector(FMath::Sign(In2.X), 0.f, 0.f) : FVector(0.f, FMath::Sign(In2.Y), 0.f)) * 1700.f; C->SetActorLocation(FVector(A.X, A.Y, 95.f + AMazeFloor::At(W, A)), false, nullptr, ETeleportType::TeleportPhysics); P->SetControlRotation((FVector(M->LocA.X, M->LocA.Y, 700.f) - A).GetSafeNormal().Rotation()); } }
		int32 Shut = 0, Open = 0, Out = 0; for (const AMazeMover* X : G->Movers) { if (X && X->Kind == EMazeMoverKind::Door) { if (X->Yard()) { Shut += X->Alpha < .01f; Open += X->Alpha > .99f; } else { Out += X->Alpha > .99f; } } }
		const float Long[] = { 3.f, 2.f, 14.f, 22.f, 14.f }; Snap(FString::Printf(TEXT("c_doors%d"), Pg), Pg == 2 ? 5.f : Long[Pg] - .8f); if (T > Long[Pg]) { const FString S = FString::Printf(TEXT("%d shut %d open, exits open %d"), Shut, Open, Out);
			if (Pg == 0) { Check(TEXT("open_by_day"), Open == 8 && Out > 0, S); } if (Pg == 1) { Check(TEXT("still_open_at_five"), Open == 8 && GM->bWarned, S); } if (Pg == 2) { Check(TEXT("shut_at_dusk"), Shut == 8 && Out > 0, S); }
			if (Pg == 3) { int32 InHere = 0; for (TActorIterator<ACharacter> It(W); It; ++It) { const FVector L = It->GetActorLocation(); InHere += !It->IsA<AMazeCharacter>() && L.Z > -500.f && G->Safe(L); } Check(TEXT("nothing_gets_in_at_night"), InHere == 0 && Shut == 8, FString::Printf(TEXT("%d in the field, janitor state %d"), InHere, G->Janitor ? int32(G->Janitor->State) : -1)); }
			if (Pg == 4) { Check(TEXT("open_in_the_morning"), Open == 8, S); UE_LOG(LogMazeVitals, Display, TEXT("VITALS DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Next(); break; } ++Pg; T = 0.f; bShot = false; } } break;
	}
#endif
}
/** -MazeMix: plays the moments of a run one after another and records what would come out of the speakers. scripts/mixread.py says how loud each one was. */
void UMazeVitalsTest::Mixing()
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazeGameState* G = W->GetGameState<AMazeGameState>(); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; if (!GM || !C || !G) { return; }
	struct FM { const TCHAR* Name; bool bMaze; const TCHAR* Snd; float Vol, Dist; int32 Range, Many; float Every, For; };
	static const FM L[] = {
		{ TEXT("field_still"), false, nullptr, 0, 0, 0, 0, 0, 5.f }, { TEXT("field_walk"), false, TEXT("SW_Step_Grass_"), .41f, 0, 0, 6, .46f, 4.f }, { TEXT("field_sprint"), false, TEXT("SW_Step_Grass_"), .68f, 0, 0, 6, .30f, 4.f }, { TEXT("pick_up"), false, TEXT("SW_It_Pick_Wood_"), 1.f, 1.2f, 0, 4, .9f, 3.f }, { TEXT("chop_wood"), false, TEXT("SW_It_Hit_Wood_"), 1.f, 1.5f, 0, 5, .8f, 3.f }, { TEXT("craft"), false, TEXT("SW_It_Craft_"), 1.f, 0, 0, 2, 1.2f, 3.f },
		{ TEXT("menu_click"), false, TEXT("SW_UI_Select"), 1.f, 0, 0, 0, 1.5f, 3.f }, { TEXT("maze_still"), true, nullptr, 0, 0, 0, 0, 0, 6.f }, { TEXT("maze_walk"), true, TEXT("SW_Step_Concrete_"), .41f, 0, 0, 6, .46f, 4.f }, { TEXT("maze_sprint"), true, TEXT("SW_Step_Concrete_"), .68f, 0, 0, 6, .30f, 4.f },
		{ TEXT("shift_warning"), true, TEXT("SW_Shift_Warning"), .95f, 0, 0, 0, 99.f, 7.f }, { TEXT("wall_moving_6m"), true, TEXT("SW_WallGrind_Loop"), .9f, 6.f, 1, 0, 99.f, 4.f }, { TEXT("wall_slam_6m"), true, TEXT("SW_WallStop_"), 1.f, 6.f, 1, 2, 99.f, 4.f }, { TEXT("plate_stop_6m"), true, TEXT("SW_Platform_Stop"), 1.f, 6.f, 1, 0, 99.f, 3.f },
		{ TEXT("jan_moan_10m"), true, TEXT("SW_Jan_Moan_"), .85f, 10.f, 1, 4, 99.f, 5.f }, { TEXT("jan_scream_8m"), true, TEXT("SW_Jan_Scream"), 1.f, 8.f, 1, 0, 99.f, 5.f }, { TEXT("chase_music"), true, TEXT("SW_Jan_Chase_Loop"), .75f, 0, 0, 0, 99.f, 4.f }, { TEXT("jan_kill"), true, TEXT("SW_Jan_Kill"), 1.f, 0, 0, 0, 99.f, 3.5f },
		{ TEXT("spi_screech_8m"), true, TEXT("SW_Spi_Screech"), 1.f, 8.f, 1, 0, 99.f, 5.f }, { TEXT("spi_steps_6m"), true, TEXT("SW_Spi_Step_"), .8f, 6.f, 1, 10, .22f, 4.f }, { TEXT("escaped"), false, TEXT("SW_Escaped"), 1.f, 0, 0, 0, 99.f, 6.f },
	};
	static int32 K = 0; static float Nx = 0.f; static double Began = 0.; static FVector Home; auto Goto = [&](bool bMaze) { FVector To = Home; if (bMaze) { const AMazeExit* E = AMazeExit::Main(W); float B = 1.e9f; for (const FVector2D& N : E->Nodes) { const float D = FVector2D::Distance(N, FVector2D(-45000., 3000.)); if (D < B) { B = D; To = FVector(N, 95.f); } } } if (FVector::Dist2D(To, C->GetActorLocation()) > 300.f) { C->SetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics); } };
	if (Step == 0) { if (P->Screen == EMazeScreen::Main && T > 8.f) { FApp::SetUnfocusedVolumeMultiplier(1.f); GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); ++Step; T = 0.f; } return; }
	if (Step == 1) { if (T > 13.f) { Home = C->GetActorLocation(); UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 240.f); Began = FPlatformTime::Seconds(); ++Step; T = 0.f; Nx = 1.6f; } return; }
	if (Step == 2)
	{
		const FM& M = L[K]; Goto(M.bMaze); G->RunTime = G->RunTime; if (!bShot && T > 1.6f) { bShot = true; UE_LOG(LogMazeVitals, Display, TEXT("MIX %s %.3f %.3f"), M.Name, FPlatformTime::Seconds() - Began, M.For); }
		if (M.Snd && T > Nx && T < 1.6f + M.For) { Nx = T + M.Every; const FString N = M.Many ? FString::Printf(TEXT("%s%d"), M.Snd, FMath::RandRange(1, M.Many)) : FString(M.Snd); if (M.Dist > 0.f) { G->PlayAt(*N, C->Camera->GetComponentLocation() + C->GetActorForwardVector() * M.Dist * 100.f, M.Vol, 1.f, M.Range); } else { G->Play2D(*N, M.Vol); } }
		if (T > 1.6f + M.For) { T = -1.2f; Nx = 1.6f; bShot = false; if (++K >= int32(UE_ARRAY_COUNT(L))) { UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(this, EAudioRecordingExportType::WavFile, TEXT("mixing"), FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SelfTest")) + TEXT("/")); ++Step; T = 0.f; } } return;
	}
	if (Step == 3 && T > 4.f) { UE_LOG(LogMazeVitals, Display, TEXT("MIX DONE")); P->ConsoleCommand(TEXT("quit")); ++Step; }
#endif
}
void UMazeVitalsTest::Net()
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameState* G = W->GetGameState<AMazeGameState>(); UMazeNet* N = UMazeNet::Get(W); if (!P || !G || !N) { return; }
	static int32 S = 0; static double Began = FPlatformTime::Seconds(); static float Had = 0.f; const bool bHost = FString(FCommandLine::Get()).Contains(TEXT("MazeVitalsNet=host")); auto Next = [&]() { ++S; T = 0.f; };
	if (FPlatformTime::Seconds() - Began > 150.) { Check(TEXT("net_time"), false, FString::FromInt(S)); P->ConsoleCommand(TEXT("quit")); return; }
	if (W->GetNetMode() == NM_Standalone) { if (S == 0 && T > (bHost ? 6.f : 22.f)) { S = 1; if (bHost) { N->Host(); } else { N->JoinAddress(TEXT("127.0.0.1")); } } return; } if (S < 2) { S = 2; T = 0.f; }
	AMazePack* K = AMazePack::Of(P); int32 Packs = 0; for (TActorIterator<AMazePack> It(W); It; ++It) { ++Packs; }
	if (S == 2 && (!bHost || (G->PlayerArray.Num() > 1 && T > 5.f))) { if (bHost) { AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); } Next(); }
	else if (S == 3 && G->bRunning && G->RunTime > 8.f) { Check(TEXT("net_own_pack"), K && Packs == (bHost ? 2 : 1), FString::FromInt(Packs)); if (!K) { P->ConsoleCommand(TEXT("quit")); return; } if (bHost) { for (TActorIterator<AMazePack> It(W); It; ++It) { It->Vital[2] = *It == K ? 80.f : 30.f; It->Kit(); } } Next(); }
	else if (S == 4 && T > 3.f) { Had = K->Vital[2]; Check(TEXT("net_sees_own_thirst"), FMath::IsNearlyEqual(Had, bHost ? 80.f : 30.f, 1.5f), FString::SanitizeFloat(Had)); Tap(EKeys::One); Next(); }
	else if (S == 5 && T > .9f && !bShot) { bShot = true; Tap(EKeys::LeftMouseButton); }
	else if (S == 5 && T > 2.4f) { bShot = false; Check(TEXT("net_drink"), K->Vital[2] > FMath::Min(98.f, Had + 40.f) && K->Slots[0].Many == 1, FString::SanitizeFloat(K->Vital[2])); Tap(EKeys::Q); Next(); }
	else if (S == 6 && T > 1.f) { Check(TEXT("net_open"), K->IsOpen()); bShot = false; Mouse(K, 0, 7); Next(); }
	else if (S == 7 && T > 1.f) { Check(TEXT("net_move"), K->Slots[7].Item == EMazeItem::Water && K->Slots[7].Many == 1 && !K->Slots[0].Many); Shot(bHost ? TEXT("net_host") : TEXT("net_join")); Next(); }
	else if (S == 8 && T > 3.f) { int32 See = 0, Loot = 0; for (TActorIterator<AMazeHands> It(W); It; ++It) { See += It->Showing() == EMazeItem::Water; } for (TActorIterator<AMazeLoot> It(W); It; ++It) { ++Loot; } Check(TEXT("net_see_what_each_other_hold"), See == 2, FString::FromInt(See)); Check(TEXT("net_loot"), Loot > 5, FString::FromInt(Loot)); if (bHost) { for (TActorIterator<AMazePack> It(W); It; ++It) { if (*It != K) { It->Vital[1] = 0.f; It->Vital[0] = .01f; } } } Next(); }
	else if (S == 9 && T > 2.f) { if (bHost) { Check(TEXT("net_told"), P->Msg.Contains(TEXT("starved")), P->Msg); } else { Check(TEXT("net_starved"), P->Me()->bOut && K->Cause == AMazePack::Starved && P->Screen == EMazeScreen::Won && !K->IsOpen(), AMazePack::Title(P).ToString()); Shot(TEXT("net_starved")); } Next(); }
	else if (S == 10 && T > (bHost ? 6.f : 2.f)) { UE_LOG(LogMazeVitals, Display, TEXT("VITALS DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Next(); }
#endif
}
/** -MazeCarry: holds every single thing and uses it, on both bodies, with a picture of each. */
void UMazeVitalsTest::Carry()
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazePack* K = AMazePack::Of(P); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; if (!GM || !C || !K) { return; }
	static int32 N = 1, Pass = 0, Shots = 0; static float Was = 9.f; UMazeSettings* S = UMazeSettings::Get(); if (Step == 0) { if (P->Screen == EMazeScreen::Main && T > 8.f) { GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); ++Step; T = 0.f; } return; } if (Step == 1) { if (T < 11.f) { return; } S->bFemale = false; ++Step; T = 0.f; N = 1; }
	if (Step > 2) { return; } for (float& V : K->Vital) { V = 50.f; } P->SetControlRotation(FRotator(Pass == 2 ? -4.f : -2.f, 90.f, 0.f));
	auto Give = [&] { for (FMazeStack& X : K->Slots) { X = FMazeStack(); } K->Slots[0].Item = EMazeItem(N); K->Slots[0].Many = 2; K->Slots[0].Left = uint8(MazeThing(EMazeItem(N)).Left); K->Held = 0; }; if (K->HeldItem() != EMazeItem(N)) { Give(); }
	static ACameraActor* Front = nullptr; if (Pass == 1 && !Front) { const FVector At = C->GetActorLocation() + FVector(-130.f, 210.f, 50.f); Front = W->SpawnActor<ACameraActor>(At, (C->GetActorLocation() + FVector(0.f, 25.f, 28.f) - At).Rotation()); Front->GetCameraComponent()->SetFieldOfView(50.f); } if (Front) { if (Pass == 1) { P->SetViewTarget(Front); } else { P->SetViewTarget(C); } }
	// Passes: his own view, from outside, her own view, and with the flashlight in the other hand.
	const FString Nm = FString::Printf(TEXT("carry%d_%03d"), Pass, N); if (!K->Hands) { return; } if (Shots == 0 && T > .62f) { Shot(*(Nm + TEXT("_a"))); Shots = 1; Was = 9.f; } else if (Shots == 1 && T > .70f) { K->Hands->Swing(); Shots = 2; Was = 0.f; } else if (Shots >= 2 && Shots < 5) { static const float At[] = { .28f, .48f, .62f }; if (K->Hands->SwingT > At[Shots - 2]) { if (!Pass || Shots == 3) { Shot(*(Nm + FString::Printf(TEXT("_%c"), TEXT('b') + Shots - 2))); } ++Shots; } }
	if (Shots >= 5 && K->Hands->SwingT >= 1.f) { if (K->Hands->Showing() != EMazeItem(N)) { Check(TEXT("carried"), false, MazeThing(EMazeItem(N)).Name); } T = 0.f; Shots = 0; if ((N += Pass ? 3 : 1) >= int32(EMazeItem::Count)) { UE_LOG(LogMazeVitals, Display, TEXT("CARRY pass %d done"), Pass); N = 1; ++Pass; S->bThirdPerson = Pass == 1; S->bFemale = Pass == 2; if (Pass == 2 || Pass == 3) { P->Hello(); } if (Pass == 3) { C->ToggleTorch(); } if (Pass > 3) { S->bFemale = S->bThirdPerson = false; UE_LOG(LogMazeVitals, Display, TEXT("VITALS DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); ++Step; } } }
#endif
}
void UMazeVitalsTest::Things()
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazePack* K = AMazePack::Of(P); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; if (!GM || !C || !K) { return; }
	auto Next = [&] { ++Step; T = 0.f; bShot = false; }; auto Snap = [&](const FString& N, float When) { if (!bShot && T > When) { bShot = true; Shot(*N); } }; auto Hand = [&](EMazeItem It, int32 N = 1) { for (FMazeStack& S : K->Slots) { S = FMazeStack(); } K->Slots[0].Item = It; K->Slots[0].Many = uint8(N); K->Slots[0].Left = uint8(MazeThing(It).Left); K->Held = 0; };
	auto Count = [&](EMazeItem It) { int32 N = 0; for (TActorIterator<AMazeLoot> L(W); L; ++L) { N += L->Item == It && !L->IsActorBeingDestroyed(); } return N; }; auto Near = [&](EMazeItem It) { AMazeLoot* B = nullptr; float D = 1.e9f; for (TActorIterator<AMazeLoot> L(W); L; ++L) { const float X = FVector::Dist2D(L->GetActorLocation(), C->GetActorLocation()); if (L->Item == It && X < D) { D = X; B = *L; } } return B; };
	static FVector Home; static AMazeLoot* Ob = nullptr; static int32 Sub = 0, Was = 0; auto Stand = [&](const FVector& At, float Yaw, float Pitch) { C->GetCharacterMovement()->StopMovementImmediately(); C->SetActorLocation(FVector(At.X, At.Y, 95.f + AMazeFloor::At(W, At)), false, nullptr, ETeleportType::TeleportPhysics); P->SetControlRotation(FRotator(Pitch, Yaw, 0.f)); C->SetActorRotation(FRotator(0.f, Yaw, 0.f)); C->FaceNow(); }; auto Face = [&](const FVector& To) { P->SetControlRotation((To - C->Camera->GetComponentLocation()).Rotation()); };
	static const EMazeItem Show[] = { EMazeItem::Axe, EMazeItem::Knife, EMazeItem::Spear, EMazeItem::Shovel, EMazeItem::HandSaw, EMazeItem::BowAndArrow, EMazeItem::Sickle, EMazeItem::Pickaxe, EMazeItem::Hoe, EMazeItem::Apple, EMazeItem::Beans, EMazeItem::Water, EMazeItem::Medkit, EMazeItem::Syringe, EMazeItem::Pumpkin, EMazeItem::CornCob, EMazeItem::Lantern, EMazeItem::Torch, EMazeItem::Bucket, EMazeItem::Waterskin, EMazeItem::Rock_Small, EMazeItem::Crate, EMazeItem::Bandage, EMazeItem::Hammer };
	const int32 NShow = UE_ARRAY_COUNT(Show); K->Vital[1] = FMath::Min(K->Vital[1], 60.f);
	if (Step == 0) { if (P->Screen == EMazeScreen::Main && T > 8.f) { GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); Next(); } return; }
	if (Step == 1)
	{
		if (T < 13.f) { return; } UMazeLootMaster* M = W->GetSubsystem<UMazeLootMaster>(); FString Miss; int32 Kinds = 0; for (int32 I = 1; I < int32(EMazeItem::Count); ++I) { if (Count(EMazeItem(I))) { ++Kinds; } else { Miss += FString(MazeThing(EMazeItem(I)).Name) + TEXT(", "); } if (!MazeMesh(EMazeItem(I))) { Check(TEXT("mesh"), false, MazeThing(EMazeItem(I)).Mesh); } }
		Check(TEXT("maze_is_stocked"), M->Placed > M->Asked * .85f, FString::Printf(TEXT("%d of %d"), M->Placed, M->Asked)); auto Natural = [](EMazeItem X) { return X == EMazeItem::Stick || X == EMazeItem::Rock_Small || X == EMazeItem::GrassTuft || X == EMazeItem::Wildflowers || X == EMazeItem::Rock_Large || X == EMazeItem::LogLong || X == EMazeItem::LogShort || X == EMazeItem::TreeDead || (X >= EMazeItem::SeedsWheat && X <= EMazeItem::SeedsCorn); }; FString Made; for (TActorIterator<AMazeLoot> L(W); L; ++L) { if (!Natural(L->Item)) { Made += FString(MazeThing(L->Item).Name) + TEXT(", "); } } Check(TEXT("nothing_ready_made_out_there"), Made.IsEmpty(), Made); Home = C->GetActorLocation(); FString Lost; const int32 Silent = MazeNoiseMissing(this, Lost); Check(TEXT("every_sound_is_there"), Silent == 0, Lost);
		int32 Bad = 0; for (TActorIterator<AMazeLoot> L(W); L; ++L) { Bad += FMath::Abs(L->GetActorLocation().Z - AMazeFloor::At(W, L->GetActorLocation())) > 40.f; } Check(TEXT("all_on_the_floor"), Bad == 0, FString::FromInt(Bad)); Ob = Near(EMazeItem::Campfire); if (Ob) { const FVector A = Ob->GetActorLocation(), D = (Home - A).GetSafeNormal2D(); Stand(A + D * 430.f, (-D).Rotation().Yaw, -14.f); } Next(); return;
	}
	if (Step == 2) { Snap(TEXT("t_camp"), 1.5f); if (T > 2.2f) { Stand(Home, 90.f, -6.f); Sub = 0; Hand(Show[0]); Next(); } return; }
	if (Step == 3) { Snap(FString::Printf(TEXT("h_%02d"), Sub), .9f); if (T > 1.15f) { if (Sub == 0) { Check(TEXT("in_the_hand"), K->Hands && K->Hands->Showing() == Show[0]); } if (++Sub < NShow) { Hand(Show[Sub]); T = 0.f; bShot = false; } else { Hand(EMazeItem::Axe); Next(); } } return; }
	if (Step == 4) { if (T > 1.f && Sub == NShow) { ++Sub; Tap(EKeys::LeftMouseButton); T = 1.f; } if (Sub > NShow) { if (K->Hands->SwingT > .42f && K->Hands->SwingT < 1.f && !bShot) { bShot = true; Shot(TEXT("s_swing")); } } if (T > 2.2f) { UMazeSettings::Get()->bThirdPerson = true; Next(); } return; }
	if (Step == 5) { Snap(TEXT("p_axe"), 1.4f); if (T > 1.8f) { Hand(EMazeItem::Torch); Next(); } return; }
	if (Step == 6) { Snap(TEXT("p_torch"), 1.4f); if (T > 1.8f) { UMazeSettings::Get()->bThirdPerson = false; Hand(EMazeItem::Axe); C->ToggleTorch(); Next(); } return; }
	if (Step == 7) { Snap(TEXT("s_both"), 1.8f); if (T > 2.2f) { C->ToggleTorch(); Hand(EMazeItem::Crate); P->SetControlRotation(FRotator(-28.f, 90.f, 0.f)); Was = Count(EMazeItem::Crate); Next(); } return; }
	if (Step == 8) { Snap(TEXT("s_ghost"), 1.2f); if (T > 1.6f) { Tap(EKeys::LeftMouseButton); Next(); } return; }
	if (Step == 9) { if (T < .6f) { return; } Check(TEXT("put_down"), Count(EMazeItem::Crate) == Was + 1 && !K->Has(0)); Ob = Near(EMazeItem::Crate); if (Ob) { Face(Ob->Box().GetCenter()); } Next(); return; }
	if (Step == 10) { Snap(TEXT("s_prompt"), .4f); if (T < .8f) { return; } Check(TEXT("sees_it"), K->Sees.Get() == Ob && !K->Tap.IsEmpty(), K->Tap + TEXT(" / ") + K->HoldFor); Hand(EMazeItem::Hammer); Was = Count(EMazeItem::Plank); Sub = 0; Next(); return; }
	if (Step == 11) { if (T > 1.f + Sub * .7f && Sub < 3) { ++Sub; Tap(EKeys::LeftMouseButton); } if (T > 3.8f) { Check(TEXT("smashed_for_planks"), Count(EMazeItem::Plank) == Was + 3, FString::FromInt(Count(EMazeItem::Plank) - Was)); Ob = AMazeLoot::Put(W, EMazeItem::TreeDead, C->GetActorLocation() * FVector(1.f, 1.f, 0.f) + FVector(0.f, 150.f, 0.f), 0.f, true); P->SetControlRotation(FRotator(-10.f, 90.f, 0.f)); Hand(EMazeItem::Axe); Sub = 0; Was = Count(EMazeItem::LogShort); Next(); } return; }
	if (Step == 12) { if (T > 1.f + Sub * .7f && Sub < 2) { ++Sub; Tap(EKeys::LeftMouseButton); } Snap(TEXT("s_felled"), 2.8f); if (T > 3.2f) { Check(TEXT("felled"), Ob && Ob->Item == EMazeItem::TreeStump && Count(EMazeItem::LogShort) == Was + 2); if (Ob) { Ob->Destroy(); } Ob = AMazeLoot::Put(W, EMazeItem::AppleTree, C->GetActorLocation() * FVector(1.f, 1.f, 0.f) + FVector(0.f, 170.f, 0.f), 0.f, true); P->SetControlRotation(FRotator(-4.f, 90.f, 0.f)); K->Held = -1; Next(); } return; }
	if (Step == 13) { if (T > .8f && !bShot) { bShot = true; Tap(EKeys::E); } if (T > 1.4f) { Check(TEXT("picked_apples"), K->Count(EMazeItem::Apple) == 3 && !Ob->bRipe, K->Tap); Ob->Destroy(); Ob = AMazeLoot::Put(W, EMazeItem::WaterPump, C->GetActorLocation() * FVector(1.f, 1.f, 0.f) + FVector(0.f, 150.f, 0.f), 0.f, true); Hand(EMazeItem::Waterskin); K->Slots[0].Left = 0; K->Vital[2] = 20.f; Next(); } return; }
	if (Step == 14) { if (T > .8f && !bShot) { bShot = true; Face(Ob->Box().GetCenter()); } if (T > 1.2f && Sub != 99) { Sub = 99; Tap(EKeys::E); } if (T > 1.8f) { Check(TEXT("drank_and_filled"), K->Vital[2] > 50.f && K->Slots[0].Left == 3, FString::SanitizeFloat(K->Vital[2])); Ob->Destroy(); Hand(EMazeItem::Stick, 3); K->Slots[1].Item = EMazeItem::Rock_Small; K->Slots[1].Many = 1; Next(); } return; }
	if (Step == 15) { if (T > .8f && !bShot) { bShot = true; Tap(EKeys::R); } if (T > 1.3f) { Check(TEXT("made_a_hatchet"), K->Count(EMazeItem::Hatchet) == 1 && K->Count(EMazeItem::Stick) == 1 && !K->Count(EMazeItem::Rock_Small)); Hand(EMazeItem::Lantern); Was = Count(EMazeItem::Lantern); Next(); } return; }
	if (Step == 16) { if (T > .8f && !bShot) { bShot = true; Tap(EKeys::G); } if (T > 1.4f) { Ob = Near(EMazeItem::Lantern); Check(TEXT("dropped_still_lit"), Count(EMazeItem::Lantern) == Was + 1 && !K->Has(0) && Ob && Ob->bOn); if (Ob) { Face(Ob->Box().GetCenter()); K->ServerAct(Ob, true); } Next(); } return; }
	if (Step == 17) { if (T < .5f) { return; } Check(TEXT("picked_back_up"), Count(EMazeItem::Lantern) == Was && K->Count(EMazeItem::Lantern) == 1); Ob = AMazeLoot::Put(W, EMazeItem::SoilRow, C->GetActorLocation() * FVector(1.f, 1.f, 0.f) + FVector(0.f, 150.f, 0.f), 0.f); Hand(EMazeItem::Potato, 2); Was = Count(EMazeItem::PotatoPlant); K->ServerAct(Ob, false); Next(); return; }
	if (Step == 18) { if (T < .5f) { return; } AMazeLoot* L = Near(EMazeItem::PotatoPlant); Check(TEXT("planted"), Count(EMazeItem::PotatoPlant) == Was + 1 && L && L->Growing() && K->Slots[0].Many == 1); AMazeJanitor* J = GM->GS()->Janitor; AMazeSky::ForceHour = 1.f; if (J) { J->SetActorLocation(C->GetActorLocation() + FVector(0.f, 620.f, 10.f), false, nullptr, ETeleportType::TeleportPhysics); J->Go(EJanitor::Search); } Hand(EMazeItem::Rock_Small, 2); P->SetControlRotation(FRotator(-2.f, 90.f, 0.f)); Next(); return; }
	if (Step == 19) { AMazeJanitor* J = GM->GS()->Janitor; if (T > .45f && !bShot) { bShot = true; Tap(EKeys::LeftMouseButton); } if (T > 1.8f) { Check(TEXT("a_rock_stops_him"), J && !J->IsActorTickEnabled() && K->Slots[0].Many == 1); Next(); } return; }
	if (Step == 20) { AMazeJanitor* J = GM->GS()->Janitor; Snap(TEXT("s_janitor"), .1f); if (T > 4.f) { Check(TEXT("then_he_gets_up"), J && J->IsActorTickEnabled()); AMazeSky::ForceHour = 13.f; if (J) { J->PutAway(); } K->Slots[4].Item = EMazeItem::Axe; K->Slots[4].Many = 1; K->Slots[5].Item = EMazeItem::Torch; K->Slots[5].Many = 1; for (int32 I = 6; I < 16; ++I) { static const EMazeItem Fill[] = { EMazeItem::Pumpkin, EMazeItem::BananaHand, EMazeItem::CookingPot, EMazeItem::AppleTree, EMazeItem::Backpack, EMazeItem::MedicineBottle, EMazeItem::BowAndArrow, EMazeItem::WaterPump, EMazeItem::Lantern, EMazeItem::Campfire }; K->Slots[I].Item = Fill[I - 6]; K->Slots[I].Many = 1; } K->Open(); Next(); } return; }
	if (Step == 21) { if (K->Pack && T > .5f) { K->Pack->Sel = 5; } Snap(TEXT("s_pack"), 1.4f); if (T > 2.f) { Tap(EKeys::E); Next(); } return; }
	if (Step == 22) { if (T < .8f) { return; } Check(TEXT("held_from_the_pack"), !K->IsOpen() && K->HeldItem() == EMazeItem::Torch); Sub = 0; Next(); return; }
	if (Step == 23)
	{
		// A few looks round the maze.
		static const EMazeItem At[] = { EMazeItem::PlanterBed, EMazeItem::WaterPump, EMazeItem::Table, EMazeItem::AppleTree, EMazeItem::Shovel, EMazeItem::PlankStack }; if (Sub < 6 && T < .1f) { Ob = Near(At[Sub]); K->Held = -1; if (Ob) { const FVector O = Ob->GetActorLocation(); FVector Best = O + FVector(350.f, 0.f, 0.f); for (int32 D = 0; D < 12; ++D) { const FVector V = O + FRotator(0.f, D * 30.f, 0.f).Vector() * (At[Sub] == EMazeItem::AppleTree ? 620.f : 370.f); if (!W->LineTraceTestByChannel(O + FVector(0, 0, 80), V + FVector(0, 0, 80), ECC_Camera)) { Best = V; break; } } Stand(Best, (O - Best).Rotation().Yaw, At[Sub] == EMazeItem::AppleTree ? 4.f : -14.f); } }
		Snap(FString::Printf(TEXT("w_%d"), Sub), 1.2f); if (T > 1.5f) { if (++Sub < 6) { T = 0.f; bShot = false; } else { UE_LOG(LogMazeVitals, Display, TEXT("VITALS DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Next(); } } return;
	}
#endif
}

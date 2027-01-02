# Sound balance, empty start, farming and the crafting page, put into the game's source on top of whatever is there. Safe to run twice.
import os,re,sys
def run(S):
    log=[]
    def ed(f,pairs):
        p=S+'/'+f; s=open(p,encoding='utf8',newline='').read(); nl='\r\n' if '\r\n' in s else '\n'; s=s.replace('\r\n','\n')
        for a,b in pairs:
            if b in s and (a not in b or s.count(a)==s.count(b)*b.count(a)): log.append('already '+f+': '+b[:50]); continue
            if s.count(a)!=1: raise RuntimeError('%s: %d times: %s'%(f,s.count(a),a[:120]))
            s=s.replace(a,b)
        open(p,'w',encoding='utf8',newline='').write(s.replace('\n',nl))
    # ---- things
    ed('MazeThings.h',[('Rock_Large, Rock_Small,\n\tCount','Rock_Large, Rock_Small,\n\tSeedsWheat, SeedsCarrot, SeedsCabbage, SeedsTomato, SeedsPumpkin, SeedsCorn, Wheat, Bread, Stew,\n\tCount')])
    rows=''
    for n,nm in(('Wheat','WHEAT'),('Carrot','CARROT'),('Cabbage','CABBAGE'),('Tomato','TOMATO'),('Pumpkin','PUMPKIN'),('Corn','CORN')):
        rows+='\t{ .Name = TEXT("%s SEEDS"), .Icon = TEXT("Seeds_%s"), .Mesh = TEXT("/Game/Maze/Pack/SM_Seeds_%s.SM_Seeds_%s"), .Kind = EMazeKind::Keep, .Verb = TEXT("Hold"), .About = { TEXT("Dig a row with a hoe or shovel,"), TEXT("then plant them in it.") }, .Gives = { 0, 0, 0 }, .Stack = 6, .Size = FVector3f(9.0f, 1.8f, 12.0f) },\t// Seeds%s\n'%(nm,n,n,n,n)
    rows+='\t{ .Name = TEXT("WHEAT"), .Icon = TEXT("Wheat"), .Mesh = TEXT("/Game/Maze/Pack/SM_Wheat.SM_Wheat"), .Kind = EMazeKind::Keep, .Verb = TEXT("Hold"), .About = { TEXT("Three of these and some water"), TEXT("make bread, over a fire.") }, .Gives = { 0, 0, 0 }, .Stack = 6, .Size = FVector3f(20.0f, 20.0f, 60.0f) },\t// Wheat\n'
    rows+='\t{ .Name = TEXT("BREAD"), .Icon = TEXT("Bread"), .Mesh = TEXT("/Game/Maze/Pack/SM_Bread.SM_Bread"), .Kind = EMazeKind::Food, .Verb = TEXT("Eat"), .About = { TEXT("Still warm."), TEXT("You grew this.") }, .Gives = { 5, 60, 0 }, .Stack = 3, .Size = FVector3f(24.0f, 12.0f, 11.0f) },\t// Bread\n'
    rows+='\t{ .Name = TEXT("STEW"), .Icon = TEXT("Stew"), .Mesh = TEXT("/Game/Maze/Pack/SM_Stew.SM_Stew"), .Kind = EMazeKind::Food, .Verb = TEXT("Eat"), .About = { TEXT("Hot, thick and filling."), TEXT("Warms you right through.") }, .Gives = { 15, 70, 30 }, .Stack = 1, .Size = FVector3f(14.5f, 14.5f, 7.0f) },\t// Stew\n'
    ed('MazeThings.cpp',[('};\nstatic_assert(UE_ARRAY_COUNT(Things)',rows+'};\nstatic_assert(UE_ARRAY_COUNT(Things)')]) if 'SeedsWheat' not in open(S+'/MazeThings.cpp',encoding='utf8').read() else 0
    s=open(S+'/MazeThings.cpp',encoding='utf8',newline='').read()
    if '.Name = TEXT("WHEAT"), .Icon = TEXT("WheatPatch")' in s: open(S+'/MazeThings.cpp','w',encoding='utf8',newline='').write(s.replace('.Name = TEXT("WHEAT"), .Icon = TEXT("WheatPatch")','.Name = TEXT("WHEAT PLANT"), .Icon = TEXT("WheatPatch")').replace('Enough for a sack of grain.','Gather it for bread and for seeds.'))
    # ---- how they sit in the hand
    c=open(S+'/MazeCarry.cpp',encoding='utf8',newline='').read(); nl='\r\n' if '\r\n' in c else '\n'
    if '// SeedsWheat' not in c:
        L=c.split(nl); last=next(i for i,l in enumerate(L) if l.rstrip().endswith('// Rock_Small')); row=lambda n:next(l for l in L if l.rstrip().endswith('// '+n)).rsplit('//',1)[0]
        add=[row('Oats').replace('Use_tip','Use_show').replace('{ 0.0f, 0.0f, 6.5f }','{ 0.0f, 0.0f, 3.2f }',1)+'// Seeds'+n for n in('Wheat','Carrot','Cabbage','Tomato','Pumpkin','Corn')]
        add+=[row('Water').replace('{ 0.0f, 0.0f, 8.5f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f }, 4.9f','{ 0.0f, 0.0f, 21.5f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f }, 2.6f').replace('Use_drink','Use_show')+'// Wheat',
              '\t{ 0.9f, { 6.0f, 0.0f, 4.6f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, 4.8f, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 1.5f, { 38.0f, 15.0f, -17.0f }, { 0.102f, 0.564f, 0.82f }, { 0.994f, -0.099f, -0.05f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0, false, false, false, Use_bite, 0.95f },\t// Bread',
              row('BowlAndSpoon')+'// Stew']
        L[last+1:last+1]=add; open(S+'/MazeCarry.cpp','w',encoding='utf8',newline='').write(nl.join(L))
    # ---- what grows, what is found
    ed('MazeLoot.cpp',[
     ('{ I::WheatPatch, I::GrainSack, 1, 0.f, {}, TEXT("Gather the wheat") }','{ I::WheatPatch, I::Wheat, 2, 0.f, {}, TEXT("Gather the wheat") }'),
     ('const TPair<I, I> Seeds[] = { ','const TPair<I, I> Seeds[] = { { I::SeedsWheat, I::WheatPatch }, { I::SeedsCarrot, I::CarrotPlant }, { I::SeedsCabbage, I::CabbagePlant }, { I::SeedsTomato, I::TomatoPlant }, { I::SeedsPumpkin, I::PumpkinPlant }, { I::SeedsCorn, I::CornStalk }, '),
     ('\n\tenum EWork {','\n\t/** The packet of seeds that comes from a plant. */\n\tI PacketOf(I X) { for (const TPair<I, I>& S : Seeds) { if (S.Value == X && S.Key >= I::SeedsWheat && S.Key <= I::SeedsCorn) { return S.Key; } } return I::None; }\n\tenum EWork {'),
     ('Drop(P->To, Over); }','Drop(P->To, Over); if (const I Sd = PacketOf(Item); Sd != I::None && FMath::FRand() < .75f) { AMazePack::Give(By->PC(), Sd, 1); } }'),
     ('static const I Finds[] = { ','static const I Finds[] = { I::SeedsWheat, I::SeedsWheat, I::SeedsCarrot, I::SeedsCabbage, I::SeedsTomato, I::SeedsPumpkin, I::SeedsCorn, '),
     ('{ I::Crate, I::Stool, I::Torch, I::Hatchet, I::Apple, I::Apple, I::Waterskin, I::Rock_Small }','{ I::Crate, I::Stool, I::Waterskin, I::Apple, I::SeedsWheat, I::Stick, I::Stick, I::Stick, I::Rock_Small, I::Rock_Small, I::GrassTuft, I::GrassTuft }'),
     ('Field(I::Stick, 25);','Field(I::Stick, 60); Field(I::GrassTuft, 45); Field(I::WheatPatch, 16); Field(I::SeedsWheat, 14); for (const I X : { I::SeedsCarrot, I::SeedsCabbage, I::SeedsTomato, I::SeedsPumpkin, I::SeedsCorn }) { Field(X, 6); }'),
    ])
    if os.path.exists(S+'/MazeNoise.cpp'): ed('MazeNoise.cpp',[('\tdefault: return TEXT("Wood");','\tcase I::SeedsWheat: case I::SeedsCarrot: case I::SeedsCabbage: case I::SeedsTomato: case I::SeedsPumpkin: case I::SeedsCorn: return TEXT("Wrap"); case I::Wheat: return TEXT("Leaf"); case I::Bread: return TEXT("Food");\n\tdefault: return TEXT("Wood");')])
    # ---- the pack
    ed('MazeVitals.h',[
     ('UPROPERTY(config) bool bStarterKit = true;','/** Off: everybody starts with nothing and makes what they need. */\n\tUPROPERTY(config) bool bStarterKit = false;'),
     ('UFUNCTION(Server, Reliable) void ServerMake(uint8 Recipe);','UFUNCTION(Server, Reliable) void ServerMake(uint8 Recipe); UFUNCTION(Server, Reliable) void ServerCraft(uint8 Which);'),
     ('void Use(int32 I); void Move(','bool NearStation(uint8 At) const; bool CanCraft(int32 Which, bool bStation = true) const;\n\tvoid Use(int32 I); void Move('),
     ('friend class UMazeVitalsTest; friend class AMazePlates;','friend class UMazeVitalsTest; friend class SMazePack; friend class AMazePlates;'),
     ('void Rules(float Dt); void Fresh();','void Rules(float Dt); void Fresh(); void Kit();'),
     ('int32 Sel = 0; void Go(AMazePack* K);','int32 Sel = 0; void Go(AMazePack* K);\n\t/** The crafting page, in place of the right half. */\n\tbool bCraft = false; int32 Page = 0, Pick = 0, CraftOver = -1; int32 Recipe() const; void Make(AMazePack* K); void Turn(AMazePack* K, int32 To); int32 CraftAt(const FVector2D& M) const;'),
     ('void Things(); void Carry();','void Things(); void Carry(); void Crafting(); void Mixing();'),
    ])
    ed('MazeVitals.cpp',[
     ('#include "MazeActors.h"\n','#include "MazeActors.h"\n#include "AudioMixerBlueprintLibrary.h"\n#include "MazeCraft.h"\n'),
     ('if (!bStarterKit) { return; }\n\tauto Put =','if (bStarterKit) { Kit(); }\n}\nvoid AMazePack::Kit()\n{\n\tauto Put ='),
     ('const float K = Count(EMazeItem::CookingPot) ? 2.1f : 1.7f;','const float K = HeldItem() == EMazeItem::Bread || HeldItem() == EMazeItem::Stew ? 1.05f : Count(EMazeItem::CookingPot) ? 2.1f : 1.7f;'),
     ('EKeys::Gamepad_Special_Left)) { Open(); }','EKeys::Gamepad_Special_Left)) { Open(); }\n\t\telse if (P->WasInputKeyJustPressed(EKeys::C)) { Open(); if (Pack) { Pack->bCraft = true; } }'),
     ('{ Vo->bMenuKey = true; } return FReply::Handled(); }\n','''{ Vo->bMenuKey = true; } return FReply::Handled(); }
	if (Q == EKeys::C || Q == EKeys::Gamepad_FaceButton_Left) { if (!Key.IsRepeat()) { bCraft = !bCraft; K->Sfx(TEXT("SW_UI_Tick")); } return FReply::Handled(); }
	if (bCraft)
	{
		const int32 Num = MazeCraft::On(Page).Num(); int32 To = Pick; static const FKey Nm[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five }; for (int32 J = 0; J < MazeCraft::Pages; ++J) { if (Q == Nm[J]) { Turn(K, J); return FReply::Handled(); } }
		if (Q == EKeys::Tab || Q == EKeys::Gamepad_RightShoulder) { Turn(K, (Page + (Key.IsShiftDown() ? MazeCraft::Pages - 1 : 1)) % MazeCraft::Pages); return FReply::Handled(); } if (Q == EKeys::Gamepad_LeftShoulder) { Turn(K, (Page + MazeCraft::Pages - 1) % MazeCraft::Pages); return FReply::Handled(); }
		if (Q == EKeys::A || Q == EKeys::Left || Q == EKeys::Gamepad_DPad_Left) { --To; } else if (Q == EKeys::D || Q == EKeys::Right || Q == EKeys::Gamepad_DPad_Right) { ++To; } else if (Q == EKeys::W || Q == EKeys::Up || Q == EKeys::Gamepad_DPad_Up) { To -= 7; } else if (Q == EKeys::S || Q == EKeys::Down || Q == EKeys::Gamepad_DPad_Down) { To += 7; }
		if (To != Pick) { if (To >= 0 && To < Num) { Pick = To; K->Sfx(TEXT("SW_UI_Hover")); } return FReply::Handled(); } if (Q == EKeys::E || Q == EKeys::Enter || Q == EKeys::Gamepad_FaceButton_Bottom) { if (!Key.IsRepeat()) { Make(K); } return FReply::Handled(); }
	}
'''),
     ('const int32 Was = Over; Over = Under(Geo, E);','const int32 Was = Over; Over = Under(Geo, E);\n\tif (Down < 0) { const int32 At = CraftAt(Cur); if (At != CraftOver) { CraftOver = At; if (At >= 0 && At < 100) { Pick = At; } if (At >= 0) { K->Sfx(TEXT("SW_UI_Hover")); } } }'),
     ('const int32 I = Under(Geo, E); if (!K || I < 0) { return FReply::Handled(); }\n','const int32 I = Under(Geo, E);\n\tif (K && I < 0 && E.GetEffectingButton() == EKeys::LeftMouseButton) { const int32 At = CraftAt(FVector2D(Board(Geo).AbsoluteToLocal(E.GetScreenSpacePosition()))); if (At >= 300) { bCraft = !bCraft; CraftOver = -1; K->Sfx(TEXT("SW_UI_Tick")); } else if (At == 200) { Make(K); } else if (At >= 100) { Turn(K, At - 100); } else if (At >= 0) { Pick = At; } }\n\tif (!K || I < 0) { return FReply::Handled(); }\n'),
     ('int32 SMazePack::OnPaint(',open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'craft_paint.inl')).read()+'int32 SMazePack::OnPaint('),
     ('\t// Right, on top: how you are, and what the chosen thing would do about it.\n','\tif (bCraft) { CraftPage(*this, K, Pen); if (bDrag && K->Has(Down)) { const double S = 132.; Pen.Box(Cur - FVector2D(S * .5, S * .55), FVector2D(S, S), FLinearColor::White, 10, Pic(FString(TEXT("_")) + Thing(K->Slots[Down].Item).Icon)); } return Layer + 14; }\n\t// Right, on top: how you are, and what the chosen thing would do about it.\n'),
     ('\tif (bDrag && K->Has(Down)) { const double S = 132.; Pen.Box(Cur - FVector2D(S * .5, S * .55), FVector2D(S, S), FLinearColor::White, 10, Pic(FString(TEXT("_")) + Thing(K->Slots[Down].Item).Icon)); }\n\treturn Layer + 14;\n}\n\n// -','\tCraftButton(Pen, TEXT("Crafting"), CraftOver == 300);\n\tif (bDrag && K->Has(Down)) { const double S = 132.; Pen.Box(Cur - FVector2D(S * .5, S * .55), FVector2D(S, S), FLinearColor::White, 10, Pic(FString(TEXT("_")) + Thing(K->Slots[Down].Item).Icon)); }\n\treturn Layer + 14;\n}\n\n// -'),
     ('Pen.Key(TEXT("Q"), FVector2D(X, Y0 + S * .5 + 4.), 14, 1.f, 1); }\n','Pen.Key(TEXT("Q"), FVector2D(X, Y0 + S * .5 + 4.), 14, 1.f, 1); const double X2 = X + W + 20.; Pen.Icon(TEXT("craft"), FVector2D(X2 + W * .5 - 13., Y0 + S * .5 - 30.), 26., Ink, 1); Pen.Key(TEXT("C"), FVector2D(X2, Y0 + S * .5 + 4.), 14, 1.f, 1); }\n'),
     ('Contains(TEXT("-MazeCarry"));','Contains(TEXT("-MazeCarry")) || FString(FCommandLine::Get()).Contains(TEXT("-MazeCraft")) || FString(FCommandLine::Get()).Contains(TEXT("-MazeMix"));'),
     ('if (FString(FCommandLine::Get()).Contains(TEXT("-MazeVitalsNet="))) { Net(); }','if (FString(FCommandLine::Get()).Contains(TEXT("-MazeMix"))) { Mixing(); } else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeCraft"))) { Crafting(); } else if (FString(FCommandLine::Get()).Contains(TEXT("-MazeVitalsNet="))) { Net(); }'),
     ('Check(TEXT("starter_kit"),','{ int32 Had = 0; for (int32 J = 0; J < AMazePack::Cells; ++J) { Had += K->Has(J); } Check(TEXT("starts_with_nothing"), Had == 0, FString::FromInt(Had)); } K->Kit(); Check(TEXT("starter_kit"),'),
     ('K->Vital[1] > 97.f && Is(0, EMazeItem::Water, 2)','K->Vital[1] > 97.f && Is(0, EMazeItem::None, 0)'),
     ('It->Vital[2] = *It == K ? 80.f : 30.f; }','It->Vital[2] = *It == K ? 80.f : 30.f; It->Kit(); }'),
     ('void UMazeVitalsTest::Net()\n',open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'craft_test.inl')).read()+open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'mix_test.inl')).read()+'void UMazeVitalsTest::Net()\n'),
    ])
    # ---- sound
    ed('MazeNet.h',[('float FxVol() const; float AmbVol() const;','float FxVol() const; float AmbVol() const;\n\t/** The game steps back while somebody close enough to hear is talking. Inside is 0 out on the grass and 1 between the walls. */\n\tfloat Duck = 1.f, Inside = 0.f;')])
    ed('MazeNet.cpp',[
     ('#include "Sound/SoundAttenuation.h"\n','#include "Sound/SoundAttenuation.h"\n#include "Sound/SoundWave.h"\n#include "AudioMixerBlueprintLibrary.h"\n#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"\n#include "MazeVoice.h"\n'),
     ('USoundBase* AMazeGameState::Snd(const TCHAR* Name)\n{\n','''/** How far each recording is turned down, in dB. They were all made as loud as they would go; this is the mix. Measured with scripts/loud.py against a voice at talking distance, which sits about 10 dB over everything but a scream. First match wins. */
static float Trim(const FString& N)
{
	static const TPair<const TCHAR*, float> Mix[] = {
		{ TEXT("SW_Wind"), -14.5f }, { TEXT("SW_Drone"), -9.f }, { TEXT("SW_Distant"), -10.f }, { TEXT("SW_Rattle"), -2.f }, { TEXT("SW_FallRush"), -5.f },
		{ TEXT("SW_Step_Concrete"), -6.5f }, { TEXT("SW_Step_Grass"), -4.5f }, { TEXT("SW_Touch_Concrete"), -7.f }, { TEXT("SW_Touch_Grass"), -5.f }, { TEXT("SW_Land"), -12.f }, { TEXT("SW_PitImpact"), -8.f },
		{ TEXT("SW_DoorGrind"), -9.f }, { TEXT("SW_WallGrind"), -8.f }, { TEXT("SW_DoorUnlock"), -13.f }, { TEXT("SW_WallStop"), -8.5f }, { TEXT("SW_Platform_Loop"), -6.5f }, { TEXT("SW_Platform_Stop"), -5.5f }, { TEXT("SW_Shift_Warning"), -12.f }, { TEXT("SW_Escaped"), -9.f },
		{ TEXT("SW_Jan_Scream"), -5.f }, { TEXT("SW_Jan_Sting"), -6.f }, { TEXT("SW_Jan_Lunge"), -6.5f }, { TEXT("SW_Jan_Growl"), -7.f }, { TEXT("SW_Jan_Moan"), -8.f }, { TEXT("SW_Jan_Lost"), -8.f }, { TEXT("SW_Jan_Kill"), -6.f }, { TEXT("SW_Jan_Crack"), -5.f }, { TEXT("SW_Jan_Hand"), -7.f }, { TEXT("SW_Jan_Breath"), -12.f }, { TEXT("SW_Jan_Chase"), -11.f }, { TEXT("SW_Heart"), -10.f },
		{ TEXT("SW_Spi_Screech"), -7.f }, { TEXT("SW_Spi_Lunge"), -7.f }, { TEXT("SW_Spi_Step"), -7.f }, { TEXT("SW_Spi_Ram"), -6.f }, { TEXT("SW_Spi_Hiss"), -3.f }, { TEXT("SW_Spi_Rage"), -8.f }, { TEXT("SW_Spi_Scrape"), -8.f }, { TEXT("SW_Spi_Kill"), -7.f }, { TEXT("SW_Spi_"), -6.5f },
		{ TEXT("SW_UI_Select"), -17.f }, { TEXT("SW_UI_Back"), -6.f }, { TEXT("SW_It_"), -7.f }, { TEXT("SW_Clack"), -4.f }, { TEXT("SW_Stone"), -3.f },
	};
	for (const TPair<const TCHAR*, float>& M : Mix) { if (N.StartsWith(M.Key)) { return M.Value; } } return 0.f;
}
/** Nothing that happens all at once may crackle or hurt: the loudest peaks are caught on the way to the speakers. */
static void Ceiling(const UObject* Ctx)
{
	static TWeakObjectPtr<USubmixEffectDynamicsProcessorPreset> Was; if (!GEngine || !GEngine->GetMainAudioDevice()) { return; } UAudioMixerBlueprintLibrary::ClearMasterSubmixEffects(Ctx); USubmixEffectDynamicsProcessorPreset* P = Was.Get(); if (!P) { P = NewObject<USubmixEffectDynamicsProcessorPreset>(GetTransientPackage()); P->AddToRoot(); Was = P; }
	FSubmixEffectDynamicsProcessorSettings S; S.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter; S.PeakMode = ESubmixEffectDynamicsPeakMode::Peak; S.LinkMode = ESubmixEffectDynamicsChannelLinkMode::Peak; S.ThresholdDb = -3.f; S.KneeBandwidthDb = 4.f; S.LookAheadMsec = 4.f; S.AttackTimeMsec = 2.f; S.ReleaseTimeMsec = 140.f; S.bAnalogMode = 0; S.bBypass = 0; S.bKeyAudition = 0;
	P->SetSettings(S); UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(Ctx, P);
}
USoundBase* AMazeGameState::Snd(const TCHAR* Name)
{
'''),
     ('\tBank.Add(Name, S); return S;','\tif (USoundWave* Wv = Cast<USoundWave>(S)) { Wv->Volume = FMath::Pow(10.f, Trim(Name) / 20.f); } Bank.Add(Name, S); return S;'),
     ('void AMazeGameState::BeginPlay()\n','static void Ceiling(const UObject* Ctx);\nvoid AMazeGameState::BeginPlay()\n'),
     ('\tauto Loop = [this](const TCHAR* N)','\tCeiling(this);\n\tauto Loop = [this](const TCHAR* N)'),
     ('return S ? S->VolEffects : 1.f; }','return (S ? S->VolEffects : 1.f) * Duck; }'),
     ('return S ? S->VolAmbience : 1.f; }','return (S ? S->VolAmbience : 1.f) * Duck; }'),
     ('\tif (Wind) { Wind->SetVolumeMultiplier(FMath::Max(.001f, AmbVol() * (','''	// Out on the grass it is still. The wind lives between the walls and comes up as you walk in.
	const float Deep = FMath::SmoothStep(25600.f, 27600.f, float(FMath::Max(FMath::Abs(Eye.X), FMath::Abs(Eye.Y)))); Inside = FMath::FInterpTo(Inside, Deep, Dt, 1.2f);
	{
		float Talk = 0.f; const UMazeVoice* Vo = UMazeVoice::Get(this); const AMazePlayerController* Mine = Cast<AMazePlayerController>(PC); const APlayerState* Me = Mine ? Mine->PlayerState.Get() : nullptr;
		for (const APlayerState* Ps : PlayerArray) { const AMazePlayerState* M = Cast<AMazePlayerState>(Ps); if (!Vo || !M || M == Me || Vo->Talking(M) <= 0.f) { continue; } const APawn* Pw = M->GetPawn(); const float D = bRunning && Pw ? float(FVector::Dist(Eye, Pw->GetActorLocation())) : 0.f; Talk = FMath::Max(Talk, 1.f - FMath::SmoothStep(2200.f, 4000.f, D)); }
		Duck = FMath::FInterpTo(Duck, 1.f - .5f * Talk, Dt, Talk > 0.f ? 10.f : 1.8f);
	}
	if (Wind) { Wind->SetVolumeMultiplier(FMath::Max(.001f, AmbVol() * (.05f + .95f * Inside) * ('''),
     ('AmbVol() * (bRunning ? .30f : .22f)','AmbVol() * (.15f + .85f * Inside) * (bRunning ? .30f : .22f)'),
     ('AmbVol() * .8f), FMath::FRandRange(.8f, 1.1f)','AmbVol() * (.35f + .45f * Inside)), FMath::FRandRange(.8f, 1.1f)'),
    ])
    ed('MazeGame.cpp',[('return FMath::Abs(L.X) < 1640.f && FMath::Abs(L.Y) < 1640.f && !(GetMovementBase()','return FMath::Abs(L.X) < 25850.f && FMath::Abs(L.Y) < 25850.f && !(GetMovementBase()')])
    return log
if __name__=='__main__': print(run(sys.argv[1]))

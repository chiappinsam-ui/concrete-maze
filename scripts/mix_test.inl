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

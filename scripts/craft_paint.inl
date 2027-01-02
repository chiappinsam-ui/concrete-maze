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
			const FMazeCraft& X = MazeCraft::All()[L[J]]; const bool bAll = K->CanCraft(L[J], false), bMark = J == S.Pick; const FVector2D At = CellAt(J);
			Pen.Round(At, CraftS, 16., Ink.CopyWithNewOpacity(bMark ? .15f : bAll ? .09f : .035f), 2, bMark ? Oxide * 1.25f : bAll ? Good : Ink.CopyWithNewOpacity(.13f), bMark ? 3.5f : bAll ? 2.f : 1.5f);
			Pen.Box(At + FVector2D(4., 4.), CraftS - FVector2D(8., 8.), FLinearColor(1.f, 1.f, 1.f, bAll ? 1.f : .34f), 3, Pic(FString(TEXT("_")) + Thing(X.Makes).Icon)); if (X.Many > 1) { Pen.Text(FString::Printf(TEXT("x%d"), X.Many), Face(Bold, 14), At + FVector2D(CraftS.X - 8., CraftS.Y - 24.), Ink.CopyWithNewOpacity(bAll ? 1.f : .5f), 4, 1.f); }
		}
		Pen.Box(FVector2D(588., 354.), FVector2D(744., 1.5), Ink.CopyWithNewOpacity(.16f), 2); const int32 R = S.Recipe();
		if (R >= 0)
		{
			const FMazeCraft& X = MazeCraft::All()[R]; const FMazeThing& Th = Thing(X.Makes); const bool bAll = K->CanCraft(R, false), bHere = K->NearStation(X.At), bGo = bAll && bHere;
			Pen.Round(FVector2D(588., 372.), FVector2D(178., 178.), 20., Ink.CopyWithNewOpacity(.07f), 2, Ink.CopyWithNewOpacity(.14f), 1.5f); Pen.Box(FVector2D(594., 378.), FVector2D(166., 166.), FLinearColor::White, 3, Pic(FString(TEXT("_")) + Th.Icon));
			FString Nm = Th.Name; if (X.Many > 1) { Nm += FString::Printf(TEXT(" x%d"), X.Many); } Pen.Text(Nm, Face(Stencil, 30), FVector2D(792., 370.), Ink, 3); Pen.Text(FString(Th.About[0]) + TEXT(" ") + Th.About[1], Face(Plain, 16), FVector2D(792., 415.), Soft, 3);
			double Nx = 792.; for (const FMazeNeed& N : X.Needs)
			{
				if (!N.N) { continue; } const int32 Have = K->Count(N.What); const bool bOk = Have >= N.N; Pen.Round(FVector2D(Nx, 444.), FVector2D(78., 78.), 14., Ink.CopyWithNewOpacity(.06f), 2, bOk ? Good : Ink.CopyWithNewOpacity(.16f), bOk ? 2.f : 1.5f); Pen.Box(FVector2D(Nx + 4., 448.), FVector2D(70., 70.), FLinearColor(1.f, 1.f, 1.f, bOk ? 1.f : .5f), 3, Pic(FString(TEXT("_")) + Thing(N.What).Icon));
				Pen.Text(FString::Printf(TEXT("%d/%d"), FMath::Min(Have, 99), N.N), Face(Bold, 17), FVector2D(Nx + 39., 525.), bOk ? Ink : Oxide * 1.35f, 3, .5f); Nx += 88.;
			}
			const bool bOver = S.CraftOver == 200; Pen.Round(MakeAt, MakeS, 16., bGo ? Oxide * (bOver ? 1.3f : 1.f) : Ink.CopyWithNewOpacity(.06f), 2, bGo ? Ink.CopyWithNewOpacity(.35f) : Ink.CopyWithNewOpacity(.14f), 1.5f); Pen.Text(TEXT("MAKE"), Face(Stencil, 28), MakeAt + FVector2D(MakeS.X * .5, 11.), bGo ? Ink : Dim, 3, .5f);
			if (X.At) { Pen.Text(X.At == Craft_Fire ? TEXT("Needs a lit campfire") : TEXT("Needs a mortar"), Face(Plain, 16), MakeAt + FVector2D(MakeS.X * .5, 70.), bHere ? Good * 1.7f : Oxide * 1.35f, 3, .5f); }
		}
		Pen.Box(FVector2D(588., 560.), FVector2D(744., 1.5), Ink.CopyWithNewOpacity(.16f), 2); double W = 588.; auto Pair = [&](const TCHAR* Key, const TCHAR* T) { W += Pen.Key(Key, FVector2D(W, 580.), 16, 1.f, 3) + 10.; W += Pen.Text(T, Face(Plain, 18), FVector2D(W, 581.), Ink, 4).X + 26.; }; Pair(TEXT("E"), TEXT("Make")); Pair(TEXT("TAB"), TEXT("Next page")); CraftButton(Pen, TEXT("Your things"), S.CraftOver == 300);
		const double Cx = 1332. - FPen::Measure(TEXT("Close"), Face(Plain, 18)).X; Pen.Text(TEXT("Close"), Face(Plain, 18), FVector2D(Cx, 581.), Ink, 4); const FVector2D Q = FPen::Measure(TEXT("Q"), Face(Bold, 16, 30)); Pen.Key(TEXT("Q"), FVector2D(Cx - 10. - FMath::Max(Q.X + 18., Q.Y + 5.), 580.), 16, 1.f, 3);
	}
}
int32 SMazePack::CraftAt(const FVector2D& M) const
{
	if (In(M, SwapAt, SwapS)) { return 300; } if (!bCraft) { return -1; } if (In(M, MakeAt, MakeS)) { return 200; } for (int32 P = 0; P < MazeCraft::Pages; ++P) { if (In(M, TabAt(P), TabS)) { return 100 + P; } }
	const int32 Num = MazeCraft::On(Page).Num(); for (int32 J = 0; J < Num; ++J) { if (In(M, CellAt(J), CraftS)) { return J; } } return -1;
}

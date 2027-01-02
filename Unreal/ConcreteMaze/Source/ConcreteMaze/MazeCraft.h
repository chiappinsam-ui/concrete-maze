#pragma once
#include "CoreMinimal.h"
#include "MazeThings.h"

/** Everything that can be made. The list is in MazeCraft.cpp and is the only place to change it: the menu, the rules and the tests all read it. */
struct FMazeNeed { EMazeItem What = EMazeItem::None; uint8 N = 0; };
struct FMazeCraft { uint8 Page = 0; EMazeItem Makes = EMazeItem::None; uint8 Many = 1; uint8 At = 0; FMazeNeed Needs[4] = {}; };
enum EMazeCraftAt : uint8 { Craft_Hand, Craft_Fire, Craft_Mortar };
namespace MazeCraft
{
	constexpr int32 Pages = 5;
	CONCRETEMAZE_API TConstArrayView<FMazeCraft> All();
	CONCRETEMAZE_API const TCHAR* Page(int32 P);
	/** Which recipes are on a page, in order. */
	CONCRETEMAZE_API TArray<int32> On(int32 P);
	/** The recipe that makes something, or -1. */
	CONCRETEMAZE_API int32 For(EMazeItem It);
	/** Where to get something, in a line. */
	CONCRETEMAZE_API FString Where(EMazeItem It);
}

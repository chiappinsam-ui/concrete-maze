#pragma once
#include "CoreMinimal.h"
#include "MazeThings.h"

/** Everything a thing can sound like. What it is made of decides which recording is used. */
enum class EMazeNoise : uint8 { Pick, Drop, Hit, Land, Arrow, Body, Chop, Knock, Mine, Dig, Leaves, Break, Harvest, Eat, FireOn, FireOff, Cook, Water, GateOpen, GateShut, Search, Plant, Grind, Rest, Climb };
/** One of the recordings called SW_It_<Group>_<n>, never the same one twice running. In the world if At is given, otherwise in the player's own ears. */
CONCRETEMAZE_API void MazePlay(const UObject* World, const TCHAR* Group, const FVector* At, float Vol = 1.f, float Pitch = 1.f);
/** Something happening to a thing at a place, with a puff of dust if it was hard enough. */
CONCRETEMAZE_API void MazeNoise(const UObject* World, const FVector& At, EMazeNoise What, EMazeItem Of);
/** Wood, Heavy, Metal, Tin, Stone, Glass, Plastic, Wrap, Cloth, Leaf, Food, Pills or Nails. */
CONCRETEMAZE_API const TCHAR* MazeStuff(EMazeItem I);
/** The sound of taking it in the hand, or of moving it about in the pack. */
CONCRETEMAZE_API void MazePickNoise(const UObject* World, EMazeItem I, const FVector* At, float Vol);
CONCRETEMAZE_API void MazeEatNoise(const UObject* World, EMazeItem I, const FVector* At, float Vol);
/** What using a thing sounds like between two moments of its motion, each from 0 to 1. */
CONCRETEMAZE_API void MazeUseNoise(const UObject* World, EMazeItem I, uint8 Use, float Was, float Now, bool bLit, const FVector* At);
/** How many recordings are missing, and their names. */
CONCRETEMAZE_API int32 MazeNoiseMissing(const UObject* World, FString& Names);

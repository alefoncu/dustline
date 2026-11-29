#include "DustlineAudio.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// El sonido lo genera FDustlineSoundGen (DustlineSoundGen.cpp); aquí solo se conecta al mezclador de Unreal.
UDustlineSynth::UDustlineSynth(const FObjectInitializer& OI) : Super(OI)
{
	NumChannels = 1;
	bAllowSpatialization = false;
	bAutoActivate = false;
}

void UDustlineSynth::SetParams(const FDustlineSoundParams& P)
{
	FScopeLock L(&Lock);
	const float Spl = FMath::Max(Params.Splash, P.Splash), Imp = FMath::Max(Params.Impact, P.Impact);
	const int32 Kind = P.Impact >= Params.Impact ? P.ImpactKind : Params.ImpactKind;
	Params = P; Params.Splash = Spl; Params.Impact = Imp; Params.ImpactKind = Kind;
}

bool UDustlineSynth::Init(int32& SampleRate)
{
	NumChannels = 1;
	Gen.Init(SampleRate);
	// grabaciones de golpes (Kenney, CC0) empaquetadas por tools/make_impacts.py
	TArray<uint8> Bank;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data") / TEXT("impacts.bin");
	const bool bOk = FFileHelper::LoadFileToArray(Bank, *Path) && Gen.LoadImpactBank(Bank.GetData(), (size_t)Bank.Num());
	UE_LOG(LogTemp, Display, TEXT("DUSTLINE sonido de choques: %d grabaciones%s"), Gen.NumImpactClips(), bOk ? TEXT("") : TEXT(" (no se encontró impacts.bin: solo sintético)"));
	return true;
}

int32 UDustlineSynth::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	FDustlineSoundParams P;
	{ FScopeLock L(&Lock); P = Params; Params.Splash = 0.f; Params.BlowOff = 0.f; Params.Impact = 0.f; }
	Gen.Render(P, OutAudio, NumSamples);
	return NumSamples;
}

#include "DustlineAudio.h"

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
	Params = P; Params.Splash = Spl; Params.Impact = Imp;
}

bool UDustlineSynth::Init(int32& SampleRate)
{
	NumChannels = 1;
	Gen.Init(SampleRate);
	return true;
}

int32 UDustlineSynth::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	FDustlineSoundParams P;
	{ FScopeLock L(&Lock); P = Params; Params.Splash = 0.f; Params.BlowOff = 0.f; Params.Impact = 0.f; }
	Gen.Render(P, OutAudio, NumSamples);
	return NumSamples;
}

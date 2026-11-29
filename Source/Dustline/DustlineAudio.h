#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "DustlineSoundGen.h"
#include "DustlineAudio.generated.h"

UCLASS()
class DUSTLINE_API UDustlineSynth : public USynthComponent
{
	GENERATED_BODY()
public:
	UDustlineSynth(const FObjectInitializer& OI);
	void SetParams(const FDustlineSoundParams& P);
protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;
private:
	FCriticalSection Lock;
	FDustlineSoundParams Params;
	FDustlineSoundGen Gen;
};

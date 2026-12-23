#include "ForgeVillagerAnim.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"

namespace
{
struct FVillagerAnimProxy : public FAnimInstanceProxy
{
	explicit FVillagerAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const UForgeVillagerAnim* Source = CastChecked<UForgeVillagerAnim>(Instance);
		Current = Source->Current;
		Previous = Source->Previous;
		Time = Source->Time;
		PreviousTime = Source->PreviousTime;
		Blend = Source->Blend;
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		if (!Current)
		{
			Output.ResetToRefPose();
			return true;
		}
		if (!Previous || Blend >= 1.f)
		{
			Sample(Current, Time, Output);
			return true;
		}
		FPoseContext From(Output), To(Output);
		Sample(Previous, PreviousTime, From);
		Sample(Current, Time, To);
		const FAnimationPoseData FromData(From), ToData(To);
		FAnimationPoseData Out(Output);
		FAnimationRuntime::BlendTwoPosesTogether(FromData, ToData, 1.f - FMath::SmoothStep(0.f, 1.f, Blend), Out);
		return true;
	}

private:
	static void Sample(const UAnimSequence* Sequence, float At, FPoseContext& Pose)
	{
		FAnimationPoseData Data(Pose);
		Sequence->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(At), false));
		// Quieto en el sitio: quien lo mueve es el actor, no la animación.
		Pose.Pose[FCompactPoseBoneIndex(0)] = Pose.Pose.GetBoneContainer().GetRefPoseTransform(FCompactPoseBoneIndex(0));
	}

	const UAnimSequence* Current = nullptr;
	const UAnimSequence* Previous = nullptr;
	float Time = 0.f;
	float PreviousTime = 0.f;
	float Blend = 1.f;
};
} // namespace

FAnimInstanceProxy* UForgeVillagerAnim::CreateAnimInstanceProxy()
{
	return new FVillagerAnimProxy(this);
}

void UForgeVillagerAnim::Play(UAnimSequence* Sequence, float StartTime, float BlendSeconds)
{
	if (!Sequence || Sequence == Current)
	{
		return;
	}
	Previous = Current;
	PreviousTime = Time;
	Current = Sequence;
	Time = StartTime;
	BlendLength = FMath::Max(0.01f, BlendSeconds);
	Blend = Previous ? 0.f : 1.f;
}

void UForgeVillagerAnim::Advance(float Seconds)
{
	const auto Loop = [Seconds](const UAnimSequence* Sequence, float& At)
	{
		if (Sequence && Sequence->GetPlayLength() > 0.f)
		{
			At = FMath::Fmod(At + Seconds, Sequence->GetPlayLength());
		}
	};
	Loop(Current, Time);
	if (Blend < 1.f)
	{
		Loop(Previous, PreviousTime);
		Blend = FMath::Min(1.f, Blend + Seconds / BlendLength);
	}
}

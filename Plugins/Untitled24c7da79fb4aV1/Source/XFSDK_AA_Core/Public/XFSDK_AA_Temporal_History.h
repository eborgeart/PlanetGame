// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

#include "Containers/StaticArray.h"
#include "Math/IntPoint.h"
#include "Math/IntRect.h"
#include "Misc/AssertionMacros.h"
#include "Templates/UnrealTemplate.h"

template <typename FrameType, int32 FrameCount>
class XFSDK_AA_Render_History
{
	static_assert(FrameCount > 0, "A render history requires at least one frame.");

public:
	const FrameType* GetPrevious(const int32 FramesAgo = 0) const
	{
		if (FramesAgo < 0 || FramesAgo >= ValidFrameCount || WriteIndex == INDEX_NONE)
			return nullptr;

		int32 ReadIndex = WriteIndex - FramesAgo;

		if (ReadIndex < 0)
			ReadIndex += FrameCount;

		return &Frames[ReadIndex];
	}

	FrameType& Advance(const FIntRect& InViewRect, const FIntPoint& InReferenceBufferSize)
	{
		check(InViewRect.Width() > 0);
		check(InViewRect.Height() > 0);
		check(InReferenceBufferSize.X > 0);
		check(InReferenceBufferSize.Y > 0);
		check(ValidFrameCount == 0 || IsCompatible(InViewRect, InReferenceBufferSize));

		WriteIndex = (WriteIndex + 1) % FrameCount;

		FrameType& Frame = Frames[WriteIndex];
		Frame = FrameType{};

		ViewRect = InViewRect;
		ReferenceBufferSize = InReferenceBufferSize;
		ValidFrameCount = FMath::Min(ValidFrameCount + 1, FrameCount);

		return Frame;
	}

	bool IsCompatible(const FIntRect& InViewRect, const FIntPoint& InReferenceBufferSize) const
	{
		return ValidFrameCount > 0 && ViewRect == InViewRect && ReferenceBufferSize == InReferenceBufferSize;
	}

	void Reset()
	{
		for (FrameType& Frame : Frames)
		{
			Frame = FrameType{};
		}

		ViewRect = FIntRect{};
		ReferenceBufferSize = FIntPoint::ZeroValue;
		WriteIndex = INDEX_NONE;
		ValidFrameCount = 0;
	}

private:
	TStaticArray<FrameType, FrameCount> Frames{};
	FIntRect ViewRect{};
	FIntPoint ReferenceBufferSize = FIntPoint::ZeroValue;
	int32 WriteIndex = INDEX_NONE;
	int32 ValidFrameCount = 0;
};

// Andriy Kalysh - 2026. All Rights Reserved.

#pragma once

namespace UE::Renderer::Private
{
class ITemporalUpscaler;
}

UE::Renderer::Private::ITemporalUpscaler* XFSDK_AA_CreateSMAATemporalUpscaler();
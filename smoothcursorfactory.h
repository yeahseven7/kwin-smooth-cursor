/*
    SPDX-License-Identifier: GPL-3.0-or-later
*/
#pragma once

#include "smoothcursor.h"
#include "effect/effect.h"

namespace KWin
{

class SmoothCursorPluginFactory final : public EffectPluginFactory
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID EffectPluginFactory_iid FILE "metadata.json")
    Q_INTERFACES(KPluginFactory)

public:
    Effect *createEffect() const override
    {
        return new SmoothCursorEffect();
    }
};

} // namespace KWin
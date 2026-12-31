#!/usr/bin/env python3
"""Wake a dedicated headless output once for a pending output configuration.
Hyprland applies scheduled monitor rules in render.preChecks; idle VFR may
otherwise never process the rule until user interaction. Keep the normal
configuration/acknowledgement path and do not force continuous frames.
"""
from pathlib import Path
p=Path('/tmp/hyprland/src/protocols/OutputManagement.cpp')
s=p.read_text()
anchor='#include "OutputManagement.hpp"'
assert s.count(anchor)==1
s=s.replace(anchor,anchor+'\n#include <aquamarine/backend/Backend.hpp>\n#include "../helpers/env/Env.hpp"',1)
old='''        if (SUCCESS)
            PROTO::outputManagement->m_pendingConfigurationSuccessEvents.emplace_back(m_self);
        else
            m_resource->sendFailed();'''
new='''        if (SUCCESS) {
            PROTO::outputManagement->m_pendingConfigurationSuccessEvents.emplace_back(m_self);
            static const bool wakeHeadless = Env::envEnabled("WEBTOP_WAKE_HEADLESS_ON_OUTPUT_CONFIG");
            if (wakeHeadless) {
                for (const auto& monitor : State::monitorState()->monitors()) {
                    if (monitor && monitor->m_enabled && monitor->m_output && monitor->m_output->getBackend() &&
                        monitor->m_name == "WEBTOP-CPU" &&
                        monitor->m_output->getBackend()->type() == Aquamarine::AQ_BACKEND_HEADLESS)
                        monitor->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_NEEDS_FRAME);
                }
            }
        } else
            m_resource->sendFailed();'''
assert s.count(old)==1
p.write_text(s.replace(old,new,1))

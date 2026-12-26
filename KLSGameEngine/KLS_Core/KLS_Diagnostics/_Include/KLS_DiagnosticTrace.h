#pragma once

#include <KLS_Core/KLS_Diagnostics/_Include/KLS_Diagnostics.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderData.h>

namespace KLS::core
{
    // Scheduler-owned trace. Each scheduler invokes a system serially.
    class KLS_DiagnosticTrace final
    {
    public:
        void skip(std::uint64_t frame, KLS_DiagnosticExecutionStatus status)
        {
            advance(frame);
            ++m_Record.m_Skips;
            ++m_TotalSkips;
            m_Record.m_Status = status;
        }

        void begin(std::uint64_t frame, const KLS_RenderSystemDataContract& contract,
            const KLS_RenderData& data, bool detailed)
        {
            advance(frame);
            ++m_Record.m_Calls;
            ++m_TotalCalls;
            m_Record.m_Status = KLS_DiagnosticExecutionStatus::Executed;
            if (!detailed) return;
            m_Record.m_HasPacketSamples = true;
            m_Record.m_Inputs.resize(contract.m_Inputs.size());
            m_Record.m_Outputs.resize(contract.m_Outputs.size());
            m_Before.resize(contract.m_Outputs.size());
            for (std::size_t i = 0; i < contract.m_Inputs.size(); ++i)
            {
                const auto type = contract.m_Inputs[i].m_Type;
                auto& sample = m_Record.m_Inputs[i];
                sample.m_Id = KLS_DiagnosticId(type.name());
                sample.m_Available |= data.isAvailable(type);
                if (data.isAvailable(type)) sample.m_Count += data.countType(type);
            }
            for (std::size_t i = 0; i < contract.m_Outputs.size(); ++i)
                m_Before[i] = data.countType(contract.m_Outputs[i].m_Type);
        }

        void finish(const KLS_RenderSystemDataContract& contract, const KLS_RenderData& data, bool success, bool detailed)
        {
            if (!success) { m_Record.m_Status = KLS_DiagnosticExecutionStatus::Failed; return; }
            if (!detailed) return;
            for (std::size_t i = 0; i < contract.m_Outputs.size(); ++i)
            {
                const auto type = contract.m_Outputs[i].m_Type;
                auto& sample = m_Record.m_Outputs[i];
                sample.m_Id = KLS_DiagnosticId(type.name());
                sample.m_Available = true;
                const auto after = data.countType(type);
                if (after >= m_Before[i]) sample.m_Count += after - m_Before[i];
            }
        }
        const KLS_DiagnosticExecution& get() const noexcept { return m_Record; }
        std::uint64_t totalCalls() const noexcept { return m_TotalCalls; }
        std::uint64_t totalSkips() const noexcept { return m_TotalSkips; }

    private:
        void advance(std::uint64_t frame)
        {
            if (m_Record.m_Frame != frame)
            {
                m_Record.m_Frame = frame;
                m_Record.m_Calls = m_Record.m_Skips = 0;
                m_Record.m_Status = KLS_DiagnosticExecutionStatus::NotRun;
                m_Record.m_HasPacketSamples = false;
                m_Record.m_Inputs.clear();
                m_Record.m_Outputs.clear();
            }
        }
        std::uint64_t m_TotalCalls = 0, m_TotalSkips = 0;
        KLS_DiagnosticExecution m_Record;
        std::vector<std::size_t> m_Before;
    };
}

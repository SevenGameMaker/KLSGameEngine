#pragma once

#include <KLS_Core/KLS_Map2D/_Include/KLS_OrderQueue.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_OrderStatus.h>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace KLS
{
    namespace core
    {
        template<typename TOrder, uint32_t Capacity, typename TExec,
            typename Handler, typename ResetExec>
        bool KLS_TickOrderQueue(KLS_OrderQueue<TOrder, Capacity>& queue,
            TExec& exec,
            float                               dt,
            Handler&& handler,
            ResetExec&& resetExec)
        {
            if (queue.empty()) return false;

            const KLS_OrderStatus status = handler(queue.front(), exec, dt);

            switch (status)
            {
            case KLS_OrderStatus::Running:
                return true;

            case KLS_OrderStatus::Succeeded:
            case KLS_OrderStatus::Failed:
                queue.pop_front();
                if (queue.empty()) { resetExec(exec); return false; }
                resetExec(exec);
                return true;

            case KLS_OrderStatus::FailedAll:
                queue.clear();
                resetExec(exec);
                return false;
            }
            return false;
        }

        template<typename TOrder, uint32_t Capacity, typename TExec, typename Handler>
        bool KLS_TickOrderQueue(KLS_OrderQueue<TOrder, Capacity>& queue,
            TExec& exec,
            float                               dt,
            Handler&& handler)
        {
            return KLS_TickOrderQueue(
                queue, exec, dt,
                std::forward<Handler>(handler),
                [](TExec& e) { e = TExec{}; });
        }

        // --- Trait: does THandler declare OnEnter / OnExit? ---
        template<typename THandler, typename TExec, typename TOrder, typename TCtx, typename = void>
        struct KLS_HasOnEnter : std::false_type {};

        template<typename THandler, typename TExec, typename TOrder, typename TCtx>
        struct KLS_HasOnEnter<THandler, TExec, TOrder, TCtx,
            std::void_t<decltype(THandler::OnEnter(
                std::declval<TExec&>(),
                std::declval<const TOrder&>(),
                std::declval<TCtx&>()))>>
            : std::true_type {};

        template<typename THandler, typename TExec, typename = void>
        struct KLS_HasOnExit : std::false_type {};

        template<typename THandler, typename TExec>
        struct KLS_HasOnExit<THandler, TExec,
            std::void_t<decltype(THandler::OnExit(std::declval<TExec&>()))>>
            : std::true_type {};

        template<typename TOrder, typename TExec, typename TCtx,
            uint32_t MaxOrderTypes = 32>
        class KLS_OrderHandlerTable
        {
        public:
            using TickFn = KLS_OrderStatus(*)(const TOrder&, TExec&, TCtx&, float);
            using EnterFn = void(*)(TExec&, const TOrder&, TCtx&);
            using ExitFn = void(*)(TExec&);

            struct Entry
            {
                TickFn  m_Tick = nullptr;
                EnterFn m_Enter = nullptr;
                ExitFn  m_Exit = nullptr;
                const char* m_Name = nullptr;
            };

            template<typename THandler>
            void Register(uint8_t orderType, const char* name) noexcept
            {
                if (orderType >= MaxOrderTypes) return;
                Entry& e = m_Entries[orderType];
                e.m_Tick = &THandler::Tick;
                e.m_Enter = SelectEnter<THandler>();
                e.m_Exit = SelectExit<THandler>();
                e.m_Name = name;
            }

            bool IsRegistered(uint8_t orderType) const noexcept
            {
                return orderType < MaxOrderTypes && m_Entries[orderType].m_Tick != nullptr;
            }

            const char* GetName(uint8_t orderType) const noexcept
            {
                return (orderType < MaxOrderTypes) ? m_Entries[orderType].m_Name : nullptr;
            }

            void Enter(uint8_t orderType, TExec& exec, const TOrder& order, TCtx& ctx) const
            {
                if (orderType >= MaxOrderTypes) return;
                const Entry& e = m_Entries[orderType];
                if (e.m_Enter) e.m_Enter(exec, order, ctx);
            }

            void Exit(uint8_t orderType, TExec& exec) const
            {
                if (orderType >= MaxOrderTypes) return;
                const Entry& e = m_Entries[orderType];
                if (e.m_Exit) e.m_Exit(exec);
            }

            KLS_OrderStatus Tick(uint8_t orderType, const TOrder& order,
                TExec& exec, TCtx& ctx, float dt) const
            {
                if (orderType >= MaxOrderTypes) return KLS_OrderStatus::Failed;
                const Entry& e = m_Entries[orderType];
                if (!e.m_Tick) return KLS_OrderStatus::Failed;
                return e.m_Tick(order, exec, ctx, dt);
            }

        private:
            template<typename THandler>
            static EnterFn SelectEnter() noexcept
            {
                if constexpr (KLS_HasOnEnter<THandler, TExec, TOrder, TCtx>::value)
                    return &THandler::OnEnter;
                else
                    return nullptr;
            }

            template<typename THandler>
            static ExitFn SelectExit() noexcept
            {
                if constexpr (KLS_HasOnExit<THandler, TExec>::value)
                    return &THandler::OnExit;
                else
                    return nullptr;
            }

            Entry m_Entries[MaxOrderTypes]{};
        };

        // ============================================================
        // Queue tick driver with enter/exit callbacks and a reset functor.
        //
        // The reset functor is called every time the exec is retired
        // (Succeeded / Failed / FailedAll). Use it to release external
        // resources (e.g. flow-field group membership) that the exec
        // owns. The default is `exec = TExec{}`.
        // ============================================================
        template<typename TOrder, uint32_t Capacity, typename TExec, typename TCtx,
            typename ResetExec>
        bool KLS_TickOrderQueueWithEnter(
            KLS_OrderQueue<TOrder, Capacity>& queue,
            TExec& exec,
            TCtx& ctx,
            float dt,
            const KLS_OrderHandlerTable<TOrder, TExec, TCtx>& table,
            ResetExec&& resetExec)
        {
            if (queue.empty()) return false;

            const TOrder& front = queue.front();
            const uint8_t type = static_cast<uint8_t>(front.m_Type);

            if (!exec.m_Entered)
            {
                table.Enter(type, exec, front, ctx);
                exec.m_Entered = true;
            }

            const KLS_OrderStatus status = table.Tick(type, front, exec, ctx, dt);

            switch (status)
            {
            case KLS_OrderStatus::Running:
                return true;

            case KLS_OrderStatus::Succeeded:
            case KLS_OrderStatus::Failed:
                table.Exit(type, exec);
                exec.m_Entered = false;
                queue.pop_front();
                if (queue.empty()) { resetExec(exec); return false; }
                resetExec(exec);
                return true;

            case KLS_OrderStatus::FailedAll:
                table.Exit(type, exec);
                exec.m_Entered = false;
                queue.clear();
                resetExec(exec);
                return false;
            }
            return false;
        }
    }
}
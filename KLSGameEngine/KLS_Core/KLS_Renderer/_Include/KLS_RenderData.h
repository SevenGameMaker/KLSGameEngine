#pragma once

#include <cstddef>
#include <iterator>
#include <memory>
#include <span>
#include <stdexcept>
#include <typeindex>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace KLS::core
{
    // Typed render packets with an optional immutable parent store. Scene preparation
    // writes the parent once per engine frame; view preparation reads it and writes
    // view-local channels. The parent must outlive its children. Resource-backed packets should
    // carry stable asset identities and resolve handles locally for immediate operations.
    class KLS_RenderData final
    {
    private:
        struct ChannelBase
        {
            virtual ~ChannelBase() = default;
            virtual void append(ChannelBase&& other) = 0;
            virtual void clear() noexcept = 0;
            virtual std::size_t size() const noexcept = 0;
        };

        template<typename T>
        struct Channel final : ChannelBase
        {
            std::vector<T> m_Values;

            void append(ChannelBase&& other) override
            {
                auto& typedOther = static_cast<Channel<T>&>(other);
                m_Values.insert(m_Values.end(),
                    std::make_move_iterator(typedOther.m_Values.begin()),
                    std::make_move_iterator(typedOther.m_Values.end()));
            }

            void clear() noexcept override { m_Values.clear(); }
            std::size_t size() const noexcept override { return m_Values.size(); }
        };

    public:
        KLS_RenderData() = default;
        KLS_RenderData(const KLS_RenderData&) = delete;
        KLS_RenderData& operator=(const KLS_RenderData&) = delete;
        KLS_RenderData(KLS_RenderData&&) noexcept = default;
        KLS_RenderData& operator=(KLS_RenderData&&) noexcept = default;

        template<typename T, typename... Args>
        T& emplace(Args&&... args)
        {
            using Value = std::remove_cv_t<T>;
            static_assert(std::is_move_constructible_v<Value>, "Render packets must be movable so producer-local stores can merge");
            ensureWritable<Value>();
            auto& channel = getOrCreate<Value>();
            channel.m_Values.emplace_back(std::forward<Args>(args)...);
            return channel.m_Values.back();
        }

        template<typename T>
        void submit(T&& value)
        {
            emplace<std::remove_cvref_t<T>>(std::forward<T>(value));
        }

        template<typename T>
        std::span<const T> get() const noexcept
        {
            const auto found = m_Channels.find(std::type_index(typeid(T)));
            if (found != m_Channels.end())
            {
                const auto& channel = static_cast<const Channel<T>&>(*found->second);
                return channel.m_Values;
            }
            return m_Parent != nullptr ? m_Parent->get<T>() : std::span<const T>{};
        }

        template<typename T>
        std::size_t count() const noexcept
        {
            const auto found = m_Channels.find(std::type_index(typeid(T)));
            if (found != m_Channels.end()) { return found->second->size(); }
            return m_Parent != nullptr ? m_Parent->count<T>() : 0;
        }

        // A parent must already be sealed. Channels cannot shadow parent channels, so
        // every packet type has one unambiguous owner within a frame/view.
        bool setParent(const KLS_RenderData* parent) noexcept
        {
            if (m_IsSealed || parent == this || (parent != nullptr && !parent->m_IsSealed)) { return false; }
            for (const KLS_RenderData* ancestor = parent; ancestor != nullptr; ancestor = ancestor->m_Parent)
            {
                if (ancestor == this) { return false; }
            }
            if (parent != nullptr)
            {
                for (const auto& [type, channel] : m_Channels)
                {
                    if (parent->hasChannel(type)) { return false; }
                }
            }
            m_Parent = parent;
            return true;
        }

        void seal() noexcept { m_IsSealed = true; }
        bool isSealed() const noexcept { return m_IsSealed; }

        // Merge a producer-local store at a synchronization point. The source is consumed.
        // Stores must not be mutated concurrently; separate stores allow parallel producers.
        void append(KLS_RenderData&& source)
        {
            if (m_IsSealed || source.m_IsSealed || this == &source)
            {
                throw std::logic_error("Cannot append sealed render data or append a store to itself");
            }
            for (const auto& [type, channel] : source.m_Channels)
            {
                if (m_Parent != nullptr && m_Parent->hasChannel(type))
                {
                    throw std::logic_error("Cannot append a render channel that shadows its parent");
                }
            }
            for (auto& [type, sourceChannel] : source.m_Channels)
            {
                const auto found = m_Channels.find(type);
                if (found == m_Channels.end())
                {
                    m_Channels.emplace(type, std::move(sourceChannel));
                }
                else
                {
                    found->second->append(std::move(*sourceChannel));
                }
            }
            source.m_Channels.clear();
            source.m_Parent = nullptr;
        }

        // Clears values but retains channel and vector capacities for reuse across frames.
        void clear() noexcept
        {
            for (auto& [type, channel] : m_Channels) { channel->clear(); }
            m_Parent = nullptr;
            m_IsSealed = false;
        }

        std::size_t channelCount() const noexcept { return m_Channels.size(); }

    private:
        bool hasChannel(std::type_index type) const noexcept
        {
            return m_Channels.find(type) != m_Channels.end() ||
                (m_Parent != nullptr && m_Parent->hasChannel(type));
        }

        template<typename T>
        void ensureWritable() const
        {
            if (m_IsSealed) { throw std::logic_error("Cannot modify sealed render data"); }
            if (m_Parent != nullptr && m_Parent->hasChannel(std::type_index(typeid(T))))
            {
                throw std::logic_error("Cannot add a render channel that shadows its parent");
            }
        }

        template<typename T>
        Channel<T>& getOrCreate()
        {
            static_assert(!std::is_reference_v<T> && !std::is_const_v<T>);
            const std::type_index type(typeid(T));
            const auto found = m_Channels.find(type);
            if (found != m_Channels.end()) { return static_cast<Channel<T>&>(*found->second); }
            auto channel = std::make_unique<Channel<T>>();
            Channel<T>& result = *channel;
            m_Channels.emplace(type, std::move(channel));
            return result;
        }

        std::unordered_map<std::type_index, std::unique_ptr<ChannelBase>> m_Channels;
        const KLS_RenderData* m_Parent = nullptr;
        bool m_IsSealed = false;
    };
}

#pragma once

#include <cstdint>
#include <functional>
#include <iosfwd>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <variant>
#include <vector>
#include <shared_mutex>

namespace KLS
{
    namespace core
    {
        using KLS_DATA_ID = uint32_t;
        using KLS_DATA_SUBSCRIPTION_ID = uint64_t;

        constexpr KLS_DATA_ID KLS_INVALID_DATA_ID = 0;
        constexpr KLS_DATA_SUBSCRIPTION_ID KLS_INVALID_DATA_SUBSCRIPTION_ID = 0;

        enum class KLS_DATA_TYPE : uint8_t
        {
            Int64 = 0,
            UInt64,
            Double,
            Boolean
        };

        enum class KLS_DATA_AGGREGATION : uint8_t
        {
            None = 0,
            Sum,
            Minimum,
            Maximum,
            Average
        };

        enum class KLS_DATA_CONTEXT_TYPE : uint8_t
        {
            Global = 0,
            Player,
            Team,
            Entity,
            Custom
        };

        using KLS_DATA_VALUE = std::variant<int64_t, uint64_t, double, bool>;

        struct KLS_DATA_CONTEXT
        {
            KLS_DATA_CONTEXT_TYPE m_Type = KLS_DATA_CONTEXT_TYPE::Global;
            uint64_t m_Id = 0;

            static KLS_DATA_CONTEXT global() noexcept;
            static KLS_DATA_CONTEXT player(uint64_t id) noexcept;
            static KLS_DATA_CONTEXT team(uint64_t id) noexcept;
            static KLS_DATA_CONTEXT entity(uint64_t id) noexcept;
            static KLS_DATA_CONTEXT custom(uint64_t id) noexcept;

            bool operator==(const KLS_DATA_CONTEXT& other) const noexcept;
            bool operator!=(const KLS_DATA_CONTEXT& other) const noexcept;
        };

        struct KLS_DATA_DEFINITION
        {
            KLS_DATA_ID m_Id = KLS_INVALID_DATA_ID;

            std::string m_Key;
            std::string m_Name;
            std::string m_Description;
            std::string m_Category;

            KLS_DATA_TYPE m_Type = KLS_DATA_TYPE::Int64;
            KLS_DATA_AGGREGATION m_Aggregation = KLS_DATA_AGGREGATION::None;
            KLS_DATA_VALUE m_DefaultValue = int64_t{ 0 };

            bool m_IsPersistent = true;
            bool m_IsReadOnly = false;
            bool m_NotifyOnChange = false;
            bool m_ShowInStatistics = false;
            bool m_ShowInPlayerSummary = false;

            uint32_t m_DisplayOrder = 0;
        };

        struct KLS_DATA_CHANGE
        {
            KLS_DATA_ID m_DataId = KLS_INVALID_DATA_ID;
            KLS_DATA_CONTEXT m_Context;
            KLS_DATA_VALUE m_OldValue = int64_t{ 0 };
            KLS_DATA_VALUE m_NewValue = int64_t{ 0 };
        };

        struct KLS_DATA_CONTEXT_VALUE
        {
            KLS_DATA_CONTEXT m_Context;
            KLS_DATA_VALUE m_Value;
        };

        class KLS_GameData final
        {
        public:

            using ChangeCallback = std::function<void(const KLS_DATA_CHANGE&)>;

            KLS_GameData() noexcept;
            ~KLS_GameData();

            KLS_GameData(const KLS_GameData&) = delete;
            KLS_GameData& operator=(const KLS_GameData&) = delete;
            KLS_GameData(KLS_GameData&&) = delete;
            KLS_GameData& operator=(KLS_GameData&&) = delete;

            // Registration and definitions.
            bool registerData(const KLS_DATA_DEFINITION& definition, KLS_DATA_ID& outId);
            bool findData(const std::string& key, KLS_DATA_ID& outId) const;
            bool hasData(KLS_DATA_ID id) const;
            bool hasData(const std::string& key) const;
            bool getDefinition(KLS_DATA_ID id, KLS_DATA_DEFINITION& outDefinition) const;
            std::vector<KLS_DATA_DEFINITION> getAllDefinitions() const;
            std::vector<KLS_DATA_DEFINITION> getDefinitionsByCategory(const std::string& category) const;

            // Generic value access.
            bool setValue(KLS_DATA_ID id, const KLS_DATA_VALUE& value);
            bool setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, const KLS_DATA_VALUE& value);
            bool getValue(KLS_DATA_ID id, KLS_DATA_VALUE& outValue) const;
            bool getValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, KLS_DATA_VALUE& outValue) const;
            bool hasValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context = KLS_DATA_CONTEXT::global()) const;
            bool removeValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context = KLS_DATA_CONTEXT::global());

            // Typed value access.
            bool setValue(KLS_DATA_ID id, int64_t value);
            bool setValue(KLS_DATA_ID id, uint64_t value);
            bool setValue(KLS_DATA_ID id, double value);
            bool setValue(KLS_DATA_ID id, bool value);

            template<typename T, typename = std::enable_if_t<
                std::is_integral<T>::value && !std::is_same<typename std::remove_cv<T>::type, bool>::value>>
            bool setValue(KLS_DATA_ID id, T value)
            {
                if constexpr (std::is_signed<T>::value)
                {
                    return setValue(id, static_cast<int64_t>(value));
                }
                else
                {
                    return setValue(id, static_cast<uint64_t>(value));
                }
            }

            bool setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, int64_t value);
            bool setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, uint64_t value);
            bool setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double value);
            bool setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, bool value);

            template<typename T, typename = std::enable_if_t<
                std::is_integral<T>::value && !std::is_same<typename std::remove_cv<T>::type, bool>::value>>
            bool setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, T value)
            {
                if constexpr (std::is_signed<T>::value)
                {
                    return setValue(id, context, static_cast<int64_t>(value));
                }
                else
                {
                    return setValue(id, context, static_cast<uint64_t>(value));
                }
            }

            bool getValue(KLS_DATA_ID id, int64_t& outValue) const;
            bool getValue(KLS_DATA_ID id, uint64_t& outValue) const;
            bool getValue(KLS_DATA_ID id, double& outValue) const;
            bool getValue(KLS_DATA_ID id, bool& outValue) const;

            bool getValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, int64_t& outValue) const;
            bool getValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, uint64_t& outValue) const;
            bool getValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double& outValue) const;
            bool getValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, bool& outValue) const;

            // Arithmetic.
            bool addValue(KLS_DATA_ID id, int64_t amount);
            bool addValue(KLS_DATA_ID id, uint64_t amount);
            bool addValue(KLS_DATA_ID id, double amount);
            bool addValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, int64_t amount);
            bool addValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, uint64_t amount);
            bool addValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double amount);

            template<typename T, typename = std::enable_if_t<
                std::is_integral<T>::value && !std::is_same<typename std::remove_cv<T>::type, bool>::value>>
            bool addValue(KLS_DATA_ID id, T amount)
            {
                if constexpr (std::is_signed<T>::value)
                {
                    return addValue(id, static_cast<int64_t>(amount));
                }
                else
                {
                    return addValue(id, static_cast<uint64_t>(amount));
                }
            }

            template<typename T, typename = std::enable_if_t<
                std::is_integral<T>::value && !std::is_same<typename std::remove_cv<T>::type, bool>::value>>
            bool addValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, T amount)
            {
                if constexpr (std::is_signed<T>::value)
                {
                    return addValue(id, context, static_cast<int64_t>(amount));
                }
                else
                {
                    return addValue(id, context, static_cast<uint64_t>(amount));
                }
            }

            bool subtractValue(KLS_DATA_ID id, int64_t amount);
            bool subtractValue(KLS_DATA_ID id, uint64_t amount);
            bool subtractValue(KLS_DATA_ID id, double amount);
            bool subtractValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, int64_t amount);
            bool subtractValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, uint64_t amount);
            bool subtractValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double amount);

            template<typename T, typename = std::enable_if_t<
                std::is_integral<T>::value && !std::is_same<typename std::remove_cv<T>::type, bool>::value>>
            bool subtractValue(KLS_DATA_ID id, T amount)
            {
                if constexpr (std::is_signed<T>::value)
                {
                    return subtractValue(id, static_cast<int64_t>(amount));
                }
                else
                {
                    return subtractValue(id, static_cast<uint64_t>(amount));
                }
            }

            template<typename T, typename = std::enable_if_t<
                std::is_integral<T>::value && !std::is_same<typename std::remove_cv<T>::type, bool>::value>>
            bool subtractValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, T amount)
            {
                if constexpr (std::is_signed<T>::value)
                {
                    return subtractValue(id, context, static_cast<int64_t>(amount));
                }
                else
                {
                    return subtractValue(id, context, static_cast<uint64_t>(amount));
                }
            }

            // Statistical sampling. Intended for Minimum, Maximum and Average definitions.
            bool recordSample(KLS_DATA_ID id, double sample);
            bool recordSample(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double sample);

            // Context enumeration.
            std::vector<KLS_DATA_CONTEXT_VALUE> getContexts(KLS_DATA_ID id) const;

            // Notifications. Callbacks are invoked outside the internal database lock.
            KLS_DATA_SUBSCRIPTION_ID subscribe(ChangeCallback callback);
            bool unsubscribe(KLS_DATA_SUBSCRIPTION_ID subscriptionId);

            // Lifecycle.
            void resetValues();
            void clearValues();
            void clear();

            // Serialization. Definitions must be registered before load().
            bool save(std::ostream& stream) const;
            bool load(std::istream& stream);

            uint64_t getValueCount() const;
            uint32_t getDefinitionCount() const;

        private:

            struct DataKey
            {
                KLS_DATA_ID m_DataId = KLS_INVALID_DATA_ID;
                KLS_DATA_CONTEXT m_Context;

                bool operator==(const DataKey& other) const noexcept;
            };

            struct DataKeyHash
            {
                size_t operator()(const DataKey& key) const noexcept;
            };

            struct StoredValue
            {
                KLS_DATA_VALUE m_Value = int64_t{ 0 };
                double m_SampleSum = 0.0;
                uint64_t m_SampleCount = 0;
            };

            struct Subscription
            {
                KLS_DATA_SUBSCRIPTION_ID m_Id = KLS_INVALID_DATA_SUBSCRIPTION_ID;
                ChangeCallback m_Callback;
            };

            bool setValueInternal(
                KLS_DATA_ID id,
                const KLS_DATA_CONTEXT& context,
                const KLS_DATA_VALUE& value,
                bool allowReadOnly);

            bool addValueInternal(
                KLS_DATA_ID id,
                const KLS_DATA_CONTEXT& context,
                const KLS_DATA_VALUE& amount,
                bool subtract);

            bool getValueInternal(
                KLS_DATA_ID id,
                const KLS_DATA_CONTEXT& context,
                KLS_DATA_VALUE& outValue) const;

            bool validateValueType(
                const KLS_DATA_DEFINITION& definition,
                const KLS_DATA_VALUE& value) const noexcept;

            void dispatchChange(const KLS_DATA_CHANGE& change) const;
            static bool isValidContext(const KLS_DATA_CONTEXT& context) noexcept;
            static bool isValidType(KLS_DATA_TYPE type) noexcept;
            static bool isValidAggregation(KLS_DATA_AGGREGATION aggregation) noexcept;
            static KLS_DATA_TYPE getValueType(const KLS_DATA_VALUE& value) noexcept;

            mutable std::shared_mutex m_Mutex;

            std::unordered_map<KLS_DATA_ID, KLS_DATA_DEFINITION> m_Definitions;
            std::unordered_map<std::string, KLS_DATA_ID> m_IdsByKey;
            std::unordered_map<DataKey, StoredValue, DataKeyHash> m_Values;
            std::vector<Subscription> m_Subscriptions;

            KLS_DATA_ID m_NextDataId;
            KLS_DATA_SUBSCRIPTION_ID m_NextSubscriptionId;
            uint64_t m_ValueCount;
        };
    }
}

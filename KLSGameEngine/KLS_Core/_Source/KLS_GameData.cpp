#include <KLS_Core/_Include/KLS_GameData.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <istream>
#include <ostream>
#include <limits>
#include <mutex>
#include <type_traits>

namespace KLS
{
    namespace core
    {
        namespace
        {
            constexpr uint32_t KLS_GAME_DATA_MAGIC = 0x4B4C5344; // KLSD
            constexpr uint32_t KLS_GAME_DATA_VERSION = 1;
            constexpr uint32_t KLS_MAX_SERIALIZED_STRING = 1024 * 1024;
            constexpr uint64_t KLS_MAX_SERIALIZED_VALUES = 10000000;

            template<typename T>
            bool writeRaw(std::ostream& stream, const T& value)
            {
                stream.write(reinterpret_cast<const char*>(&value), sizeof(T));
                return stream.good();
            }

            template<typename T>
            bool readRaw(std::istream& stream, T& value)
            {
                stream.read(reinterpret_cast<char*>(&value), sizeof(T));
                return stream.good();
            }

            bool writeString(std::ostream& stream, const std::string& value)
            {
                if (value.size() > KLS_MAX_SERIALIZED_STRING)
                {
                    return false;
                }

                const uint32_t size = static_cast<uint32_t>(value.size());

                if (!writeRaw(stream, size))
                {
                    return false;
                }

                if (size != 0)
                {
                    stream.write(value.data(), size);
                }

                return stream.good();
            }

            bool readString(std::istream& stream, std::string& value)
            {
                uint32_t size = 0;

                if (!readRaw(stream, size) || size > KLS_MAX_SERIALIZED_STRING)
                {
                    return false;
                }

                value.clear();
                value.resize(size);

                if (size != 0)
                {
                    stream.read(&value[0], size);
                }

                return stream.good();
            }

            bool writeValue(std::ostream& stream, const KLS_DATA_VALUE& value)
            {
                const uint8_t type = static_cast<uint8_t>(value.index());

                if (!writeRaw(stream, type))
                {
                    return false;
                }

                switch (value.index())
                {
                    case 0:
                        return writeRaw(stream, std::get<int64_t>(value));

                    case 1:
                        return writeRaw(stream, std::get<uint64_t>(value));

                    case 2:
                        return writeRaw(stream, std::get<double>(value));

                    case 3:
                        return writeRaw(stream, std::get<bool>(value));

                    default:
                        return false;
                }
            }

            bool readValue(std::istream& stream, KLS_DATA_VALUE& value)
            {
                uint8_t type = 0;

                if (!readRaw(stream, type))
                {
                    return false;
                }

                switch (type)
                {
                    case 0:
                    {
                        int64_t v = 0;
                        if (!readRaw(stream, v)) return false;
                        value = v;
                        return true;
                    }

                    case 1:
                    {
                        uint64_t v = 0;
                        if (!readRaw(stream, v)) return false;
                        value = v;
                        return true;
                    }

                    case 2:
                    {
                        double v = 0.0;
                        if (!readRaw(stream, v) || !std::isfinite(v)) return false;
                        value = v;
                        return true;
                    }

                    case 3:
                    {
                        bool v = false;
                        if (!readRaw(stream, v)) return false;
                        value = v;
                        return true;
                    }

                    default:
                        return false;
                }
            }

            bool addSigned(int64_t current, int64_t amount, bool subtract, int64_t& result)
            {
                if (subtract)
                {
                    if (amount == std::numeric_limits<int64_t>::min())
                    {
                        return false;
                    }

                    amount = -amount;
                }

                if ((amount > 0 && current > std::numeric_limits<int64_t>::max() - amount) ||
                    (amount < 0 && current < std::numeric_limits<int64_t>::min() - amount))
                {
                    return false;
                }

                result = current + amount;
                return true;
            }

            bool addUnsigned(uint64_t current, uint64_t amount, bool subtract, uint64_t& result)
            {
                if (subtract)
                {
                    if (amount > current)
                    {
                        return false;
                    }

                    result = current - amount;
                    return true;
                }

                if (current > std::numeric_limits<uint64_t>::max() - amount)
                {
                    return false;
                }

                result = current + amount;
                return true;
            }
        }

        KLS_DATA_CONTEXT KLS_DATA_CONTEXT::global() noexcept
        {
            return { KLS_DATA_CONTEXT_TYPE::Global, 0 };
        }

        KLS_DATA_CONTEXT KLS_DATA_CONTEXT::player(uint64_t id) noexcept
        {
            return { KLS_DATA_CONTEXT_TYPE::Player, id };
        }

        KLS_DATA_CONTEXT KLS_DATA_CONTEXT::team(uint64_t id) noexcept
        {
            return { KLS_DATA_CONTEXT_TYPE::Team, id };
        }

        KLS_DATA_CONTEXT KLS_DATA_CONTEXT::entity(uint64_t id) noexcept
        {
            return { KLS_DATA_CONTEXT_TYPE::Entity, id };
        }

        KLS_DATA_CONTEXT KLS_DATA_CONTEXT::custom(uint64_t id) noexcept
        {
            return { KLS_DATA_CONTEXT_TYPE::Custom, id };
        }

        bool KLS_DATA_CONTEXT::operator==(const KLS_DATA_CONTEXT& other) const noexcept
        {
            return m_Type == other.m_Type && m_Id == other.m_Id;
        }

        bool KLS_DATA_CONTEXT::operator!=(const KLS_DATA_CONTEXT& other) const noexcept
        {
            return !(*this == other);
        }

        KLS_GameData::KLS_GameData() noexcept
            : m_NextDataId(1),
              m_NextSubscriptionId(1),
              m_ValueCount(0)
        {
        }

        KLS_GameData::~KLS_GameData() = default;

        bool KLS_GameData::DataKey::operator==(const DataKey& other) const noexcept
        {
            return m_DataId == other.m_DataId && m_Context == other.m_Context;
        }

        size_t KLS_GameData::DataKeyHash::operator()(const DataKey& key) const noexcept
        {
            const uint64_t a = static_cast<uint64_t>(key.m_DataId);
            const uint64_t b = key.m_Context.m_Id;
            const uint64_t c = static_cast<uint64_t>(key.m_Context.m_Type);

            uint64_t hash = a;
            hash ^= b + 0x9E3779B97F4A7C15ULL + (hash << 6) + (hash >> 2);
            hash ^= c + 0x9E3779B97F4A7C15ULL + (hash << 6) + (hash >> 2);

            return static_cast<size_t>(hash);
        }

        bool KLS_GameData::isValidContext(const KLS_DATA_CONTEXT& context) noexcept
        {
            return static_cast<uint8_t>(context.m_Type) <=
                static_cast<uint8_t>(KLS_DATA_CONTEXT_TYPE::Custom);
        }

        bool KLS_GameData::isValidType(KLS_DATA_TYPE type) noexcept
        {
            return static_cast<uint8_t>(type) <= static_cast<uint8_t>(KLS_DATA_TYPE::Boolean);
        }

        bool KLS_GameData::isValidAggregation(KLS_DATA_AGGREGATION aggregation) noexcept
        {
            return static_cast<uint8_t>(aggregation) <=
                static_cast<uint8_t>(KLS_DATA_AGGREGATION::Average);
        }

        KLS_DATA_TYPE KLS_GameData::getValueType(const KLS_DATA_VALUE& value) noexcept
        {
            switch (value.index())
            {
                case 0: return KLS_DATA_TYPE::Int64;
                case 1: return KLS_DATA_TYPE::UInt64;
                case 2: return KLS_DATA_TYPE::Double;
                case 3: return KLS_DATA_TYPE::Boolean;
                default: return KLS_DATA_TYPE::Int64;
            }
        }

        bool KLS_GameData::validateValueType(
            const KLS_DATA_DEFINITION& definition,
            const KLS_DATA_VALUE& value) const noexcept
        {
            return isValidType(definition.m_Type) &&
                getValueType(value) == definition.m_Type;
        }

        bool KLS_GameData::registerData(
            const KLS_DATA_DEFINITION& definition,
            KLS_DATA_ID& outId)
        {
            outId = KLS_INVALID_DATA_ID;

            if (definition.m_Key.empty() ||
                !isValidType(definition.m_Type) ||
                !isValidAggregation(definition.m_Aggregation) ||
                getValueType(definition.m_DefaultValue) != definition.m_Type)
            {
                return false;
            }

            std::unique_lock<std::shared_mutex> lock(m_Mutex);

            const auto existing = m_IdsByKey.find(definition.m_Key);

            if (existing != m_IdsByKey.end())
            {
                const auto definitionIt = m_Definitions.find(existing->second);

                if (definitionIt == m_Definitions.end() ||
                    definitionIt->second.m_Type != definition.m_Type ||
                    definitionIt->second.m_Aggregation != definition.m_Aggregation)
                {
                    return false;
                }

                outId = existing->second;
                return true;
            }

            if (m_NextDataId == KLS_INVALID_DATA_ID)
            {
                return false;
            }

            KLS_DATA_DEFINITION storedDefinition = definition;
            storedDefinition.m_Id = m_NextDataId;

            outId = m_NextDataId;
            ++m_NextDataId;

            m_IdsByKey.emplace(storedDefinition.m_Key, outId);
            m_Definitions.emplace(outId, std::move(storedDefinition));

            return true;
        }

        bool KLS_GameData::findData(const std::string& key, KLS_DATA_ID& outId) const
        {
            outId = KLS_INVALID_DATA_ID;
            std::shared_lock<std::shared_mutex> lock(m_Mutex);

            const auto it = m_IdsByKey.find(key);

            if (it == m_IdsByKey.end())
            {
                return false;
            }

            outId = it->second;
            return true;
        }

        bool KLS_GameData::hasData(KLS_DATA_ID id) const
        {
            std::shared_lock<std::shared_mutex> lock(m_Mutex);
            return m_Definitions.find(id) != m_Definitions.end();
        }

        bool KLS_GameData::hasData(const std::string& key) const
        {
            std::shared_lock<std::shared_mutex> lock(m_Mutex);
            return m_IdsByKey.find(key) != m_IdsByKey.end();
        }

        bool KLS_GameData::getDefinition(
            KLS_DATA_ID id,
            KLS_DATA_DEFINITION& outDefinition) const
        {
            std::shared_lock<std::shared_mutex> lock(m_Mutex);

            const auto it = m_Definitions.find(id);

            if (it == m_Definitions.end())
            {
                return false;
            }

            outDefinition = it->second;
            return true;
        }

        std::vector<KLS_DATA_DEFINITION> KLS_GameData::getAllDefinitions() const
        {
            std::vector<KLS_DATA_DEFINITION> result;
            std::shared_lock<std::shared_mutex> lock(m_Mutex);

            result.reserve(m_Definitions.size());

            for (const auto& entry : m_Definitions)
            {
                result.push_back(entry.second);
            }

            std::sort(result.begin(), result.end(),
                [](const KLS_DATA_DEFINITION& a, const KLS_DATA_DEFINITION& b)
                {
                    return a.m_Id < b.m_Id;
                });

            return result;
        }

        std::vector<KLS_DATA_DEFINITION> KLS_GameData::getDefinitionsByCategory(
            const std::string& category) const
        {
            std::vector<KLS_DATA_DEFINITION> result;
            std::shared_lock<std::shared_mutex> lock(m_Mutex);

            for (const auto& entry : m_Definitions)
            {
                if (entry.second.m_Category == category)
                {
                    result.push_back(entry.second);
                }
            }

            std::sort(result.begin(), result.end(),
                [](const KLS_DATA_DEFINITION& a, const KLS_DATA_DEFINITION& b)
                {
                    if (a.m_DisplayOrder != b.m_DisplayOrder)
                    {
                        return a.m_DisplayOrder < b.m_DisplayOrder;
                    }

                    return a.m_Id < b.m_Id;
                });

            return result;
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, const KLS_DATA_VALUE& value)
        {
            return setValue(id, KLS_DATA_CONTEXT::global(), value);
        }

        bool KLS_GameData::setValue(
            KLS_DATA_ID id,
            const KLS_DATA_CONTEXT& context,
            const KLS_DATA_VALUE& value)
        {
            return setValueInternal(id, context, value, false);
        }

        bool KLS_GameData::setValueInternal(
            KLS_DATA_ID id,
            const KLS_DATA_CONTEXT& context,
            const KLS_DATA_VALUE& value,
            bool allowReadOnly)
        {
            KLS_DATA_CHANGE change;
            bool notify = false;

            {
                std::unique_lock<std::shared_mutex> lock(m_Mutex);

                const auto definitionIt = m_Definitions.find(id);

                if (definitionIt == m_Definitions.end() ||
                    !isValidContext(context) ||
                    !validateValueType(definitionIt->second, value) ||
                    (definitionIt->second.m_IsReadOnly && !allowReadOnly))
                {
                    return false;
                }

                const DataKey key{ id, context };
                auto valueIt = m_Values.find(key);

                const KLS_DATA_VALUE oldValue =
                    (valueIt == m_Values.end())
                    ? definitionIt->second.m_DefaultValue
                    : valueIt->second.m_Value;

                if (oldValue == value)
                {
                    return true;
                }

                if (valueIt == m_Values.end())
                {
                    StoredValue stored;
                    stored.m_Value = value;
                    m_Values.emplace(key, std::move(stored));
                    ++m_ValueCount;
                }
                else
                {
                    valueIt->second.m_Value = value;
                    valueIt->second.m_SampleSum = 0.0;
                    valueIt->second.m_SampleCount = 0;
                }

                notify = definitionIt->second.m_NotifyOnChange;

                if (notify)
                {
                    change.m_DataId = id;
                    change.m_Context = context;
                    change.m_OldValue = oldValue;
                    change.m_NewValue = value;
                }
            }

            if (notify)
            {
                dispatchChange(change);
            }

            return true;
        }

        bool KLS_GameData::getValue(
            KLS_DATA_ID id,
            KLS_DATA_VALUE& outValue) const
        {
            return getValue(id, KLS_DATA_CONTEXT::global(), outValue);
        }

        bool KLS_GameData::getValue(
            KLS_DATA_ID id,
            const KLS_DATA_CONTEXT& context,
            KLS_DATA_VALUE& outValue) const
        {
            return getValueInternal(id, context, outValue);
        }

        bool KLS_GameData::getValueInternal(
            KLS_DATA_ID id,
            const KLS_DATA_CONTEXT& context,
            KLS_DATA_VALUE& outValue) const
        {
            std::shared_lock<std::shared_mutex> lock(m_Mutex);

            const auto definitionIt = m_Definitions.find(id);

            if (definitionIt == m_Definitions.end() || !isValidContext(context))
            {
                return false;
            }

            const auto valueIt = m_Values.find(DataKey{ id, context });

            if (valueIt == m_Values.end())
            {
                outValue = definitionIt->second.m_DefaultValue;
                return true;
            }

            outValue = valueIt->second.m_Value;
            return true;
        }

        bool KLS_GameData::hasValue(
            KLS_DATA_ID id,
            const KLS_DATA_CONTEXT& context) const
        {
            std::shared_lock<std::shared_mutex> lock(m_Mutex);
            return m_Values.find(DataKey{ id, context }) != m_Values.end();
        }

        bool KLS_GameData::removeValue(
            KLS_DATA_ID id,
            const KLS_DATA_CONTEXT& context)
        {
            std::unique_lock<std::shared_mutex> lock(m_Mutex);

            if (m_Definitions.find(id) == m_Definitions.end() || !isValidContext(context))
            {
                return false;
            }

            const auto it = m_Values.find(DataKey{ id, context });

            if (it == m_Values.end())
            {
                return false;
            }

            m_Values.erase(it);
            --m_ValueCount;
            return true;
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, int64_t value)
        {
            return setValue(id, KLS_DATA_CONTEXT::global(), value);
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, uint64_t value)
        {
            return setValue(id, KLS_DATA_CONTEXT::global(), value);
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, double value)
        {
            return setValue(id, KLS_DATA_CONTEXT::global(), value);
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, bool value)
        {
            return setValue(id, KLS_DATA_CONTEXT::global(), value);
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, int64_t value)
        {
            return setValue(id, context, KLS_DATA_VALUE{ value });
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, uint64_t value)
        {
            return setValue(id, context, KLS_DATA_VALUE{ value });
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double value)
        {
            if (!std::isfinite(value)) return false;
            return setValue(id, context, KLS_DATA_VALUE{ value });
        }

        bool KLS_GameData::setValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, bool value)
        {
            return setValue(id, context, KLS_DATA_VALUE{ value });
        }

        bool KLS_GameData::getValue(KLS_DATA_ID id, int64_t& outValue) const
        {
            return getValue(id, KLS_DATA_CONTEXT::global(), outValue);
        }

        bool KLS_GameData::getValue(KLS_DATA_ID id, uint64_t& outValue) const
        {
            return getValue(id, KLS_DATA_CONTEXT::global(), outValue);
        }

        bool KLS_GameData::getValue(KLS_DATA_ID id, double& outValue) const
        {
            return getValue(id, KLS_DATA_CONTEXT::global(), outValue);
        }

        bool KLS_GameData::getValue(KLS_DATA_ID id, bool& outValue) const
        {
            return getValue(id, KLS_DATA_CONTEXT::global(), outValue);
        }

        bool KLS_GameData::getValue(
            KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, int64_t& outValue) const
        {
            KLS_DATA_VALUE value;
            if (!getValue(id, context, value) || !std::holds_alternative<int64_t>(value)) return false;
            outValue = std::get<int64_t>(value);
            return true;
        }

        bool KLS_GameData::getValue(
            KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, uint64_t& outValue) const
        {
            KLS_DATA_VALUE value;
            if (!getValue(id, context, value) || !std::holds_alternative<uint64_t>(value)) return false;
            outValue = std::get<uint64_t>(value);
            return true;
        }

        bool KLS_GameData::getValue(
            KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double& outValue) const
        {
            KLS_DATA_VALUE value;
            if (!getValue(id, context, value) || !std::holds_alternative<double>(value)) return false;
            outValue = std::get<double>(value);
            return true;
        }

        bool KLS_GameData::getValue(
            KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, bool& outValue) const
        {
            KLS_DATA_VALUE value;
            if (!getValue(id, context, value) || !std::holds_alternative<bool>(value)) return false;
            outValue = std::get<bool>(value);
            return true;
        }

        bool KLS_GameData::addValue(KLS_DATA_ID id, int64_t amount)
        {
            return addValue(id, KLS_DATA_CONTEXT::global(), amount);
        }

        bool KLS_GameData::addValue(KLS_DATA_ID id, uint64_t amount)
        {
            return addValue(id, KLS_DATA_CONTEXT::global(), amount);
        }

        bool KLS_GameData::addValue(KLS_DATA_ID id, double amount)
        {
            return addValue(id, KLS_DATA_CONTEXT::global(), amount);
        }

        bool KLS_GameData::addValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, int64_t amount)
        {
            return addValueInternal(id, context, KLS_DATA_VALUE{ amount }, false);
        }

        bool KLS_GameData::addValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, uint64_t amount)
        {
            return addValueInternal(id, context, KLS_DATA_VALUE{ amount }, false);
        }

        bool KLS_GameData::addValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double amount)
        {
            if (!std::isfinite(amount)) return false;
            return addValueInternal(id, context, KLS_DATA_VALUE{ amount }, false);
        }

        bool KLS_GameData::subtractValue(KLS_DATA_ID id, int64_t amount)
        {
            return subtractValue(id, KLS_DATA_CONTEXT::global(), amount);
        }

        bool KLS_GameData::subtractValue(KLS_DATA_ID id, uint64_t amount)
        {
            return subtractValue(id, KLS_DATA_CONTEXT::global(), amount);
        }

        bool KLS_GameData::subtractValue(KLS_DATA_ID id, double amount)
        {
            return subtractValue(id, KLS_DATA_CONTEXT::global(), amount);
        }

        bool KLS_GameData::subtractValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, int64_t amount)
        {
            return addValueInternal(id, context, KLS_DATA_VALUE{ amount }, true);
        }

        bool KLS_GameData::subtractValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, uint64_t amount)
        {
            return addValueInternal(id, context, KLS_DATA_VALUE{ amount }, true);
        }

        bool KLS_GameData::subtractValue(KLS_DATA_ID id, const KLS_DATA_CONTEXT& context, double amount)
        {
            if (!std::isfinite(amount)) return false;
            return addValueInternal(id, context, KLS_DATA_VALUE{ amount }, true);
        }

        bool KLS_GameData::addValueInternal(
            KLS_DATA_ID id,
            const KLS_DATA_CONTEXT& context,
            const KLS_DATA_VALUE& amount,
            bool subtract)
        {
            KLS_DATA_CHANGE change;
            bool notify = false;

            {
                std::unique_lock<std::shared_mutex> lock(m_Mutex);

                const auto definitionIt = m_Definitions.find(id);

                if (definitionIt == m_Definitions.end() ||
                    !isValidContext(context) ||
                    definitionIt->second.m_IsReadOnly ||
                    definitionIt->second.m_Type != getValueType(amount) ||
                    definitionIt->second.m_Type == KLS_DATA_TYPE::Boolean)
                {
                    return false;
                }

                const DataKey key{ id, context };
                auto valueIt = m_Values.find(key);

                const KLS_DATA_VALUE oldValue =
                    (valueIt == m_Values.end())
                    ? definitionIt->second.m_DefaultValue
                    : valueIt->second.m_Value;

                KLS_DATA_VALUE newValue;

                if (std::holds_alternative<int64_t>(oldValue))
                {
                    int64_t result = 0;
                    if (!addSigned(std::get<int64_t>(oldValue), std::get<int64_t>(amount), subtract, result))
                    {
                        return false;
                    }
                    newValue = result;
                }
                else if (std::holds_alternative<uint64_t>(oldValue))
                {
                    uint64_t result = 0;
                    if (!addUnsigned(std::get<uint64_t>(oldValue), std::get<uint64_t>(amount), subtract, result))
                    {
                        return false;
                    }
                    newValue = result;
                }
                else if (std::holds_alternative<double>(oldValue))
                {
                    const double delta = std::get<double>(amount);
                    const double result = std::get<double>(oldValue) + (subtract ? -delta : delta);

                    if (!std::isfinite(result))
                    {
                        return false;
                    }

                    newValue = result;
                }
                else
                {
                    return false;
                }

                if (valueIt == m_Values.end())
                {
                    StoredValue stored;
                    stored.m_Value = newValue;
                    m_Values.emplace(key, std::move(stored));
                    ++m_ValueCount;
                }
                else
                {
                    valueIt->second.m_Value = newValue;
                    valueIt->second.m_SampleSum = 0.0;
                    valueIt->second.m_SampleCount = 0;
                }

                notify = definitionIt->second.m_NotifyOnChange;

                if (notify)
                {
                    change.m_DataId = id;
                    change.m_Context = context;
                    change.m_OldValue = oldValue;
                    change.m_NewValue = newValue;
                }
            }

            if (notify)
            {
                dispatchChange(change);
            }

            return true;
        }

        bool KLS_GameData::recordSample(KLS_DATA_ID id, double sample)
        {
            return recordSample(id, KLS_DATA_CONTEXT::global(), sample);
        }

        bool KLS_GameData::recordSample(
            KLS_DATA_ID id,
            const KLS_DATA_CONTEXT& context,
            double sample)
        {
            if (!std::isfinite(sample))
            {
                return false;
            }

            KLS_DATA_CHANGE change;
            bool notify = false;

            {
                std::unique_lock<std::shared_mutex> lock(m_Mutex);

                const auto definitionIt = m_Definitions.find(id);

                if (definitionIt == m_Definitions.end() ||
                    !isValidContext(context) ||
                    definitionIt->second.m_IsReadOnly ||
                    definitionIt->second.m_Type != KLS_DATA_TYPE::Double ||
                    (definitionIt->second.m_Aggregation != KLS_DATA_AGGREGATION::Minimum &&
                     definitionIt->second.m_Aggregation != KLS_DATA_AGGREGATION::Maximum &&
                     definitionIt->second.m_Aggregation != KLS_DATA_AGGREGATION::Average))
                {
                    return false;
                }

                const DataKey key{ id, context };
                auto valueIt = m_Values.find(key);

                StoredValue stored;

                if (valueIt != m_Values.end())
                {
                    stored = valueIt->second;
                }
                else
                {
                    stored.m_Value = definitionIt->second.m_DefaultValue;
                }

                const double oldValue = std::get<double>(stored.m_Value);
                double newValue = sample;

                switch (definitionIt->second.m_Aggregation)
                {
                    case KLS_DATA_AGGREGATION::Minimum:
                        newValue = (valueIt == m_Values.end() || sample < oldValue) ? sample : oldValue;
                        break;

                    case KLS_DATA_AGGREGATION::Maximum:
                        newValue = (valueIt == m_Values.end() || sample > oldValue) ? sample : oldValue;
                        break;

                    case KLS_DATA_AGGREGATION::Average:
                        if (stored.m_SampleCount == std::numeric_limits<uint64_t>::max())
                        {
                            return false;
                        }

                        stored.m_SampleSum += sample;

                        if (!std::isfinite(stored.m_SampleSum))
                        {
                            return false;
                        }

                        ++stored.m_SampleCount;
                        newValue = stored.m_SampleSum / static_cast<double>(stored.m_SampleCount);
                        break;

                    default:
                        return false;
                }

                stored.m_Value = newValue;

                if (valueIt == m_Values.end())
                {
                    m_Values.emplace(key, std::move(stored));
                    ++m_ValueCount;
                }
                else
                {
                    valueIt->second = std::move(stored);
                }

                notify = definitionIt->second.m_NotifyOnChange && oldValue != newValue;

                if (notify)
                {
                    change.m_DataId = id;
                    change.m_Context = context;
                    change.m_OldValue = oldValue;
                    change.m_NewValue = newValue;
                }
            }

            if (notify)
            {
                dispatchChange(change);
            }

            return true;
        }

        std::vector<KLS_DATA_CONTEXT_VALUE> KLS_GameData::getContexts(KLS_DATA_ID id) const
        {
            std::vector<KLS_DATA_CONTEXT_VALUE> result;
            std::shared_lock<std::shared_mutex> lock(m_Mutex);

            if (m_Definitions.find(id) == m_Definitions.end())
            {
                return result;
            }

            for (const auto& entry : m_Values)
            {
                if (entry.first.m_DataId == id)
                {
                    result.push_back({ entry.first.m_Context, entry.second.m_Value });
                }
            }

            return result;
        }

        KLS_DATA_SUBSCRIPTION_ID KLS_GameData::subscribe(ChangeCallback callback)
        {
            if (!callback)
            {
                return KLS_INVALID_DATA_SUBSCRIPTION_ID;
            }

            std::unique_lock<std::shared_mutex> lock(m_Mutex);

            if (m_NextSubscriptionId == KLS_INVALID_DATA_SUBSCRIPTION_ID)
            {
                return KLS_INVALID_DATA_SUBSCRIPTION_ID;
            }

            const KLS_DATA_SUBSCRIPTION_ID id = m_NextSubscriptionId++;

            m_Subscriptions.push_back({ id, std::move(callback) });

            return id;
        }

        bool KLS_GameData::unsubscribe(KLS_DATA_SUBSCRIPTION_ID subscriptionId)
        {
            std::unique_lock<std::shared_mutex> lock(m_Mutex);

            const auto it = std::find_if(
                m_Subscriptions.begin(),
                m_Subscriptions.end(),
                [subscriptionId](const Subscription& subscription)
                {
                    return subscription.m_Id == subscriptionId;
                });

            if (it == m_Subscriptions.end())
            {
                return false;
            }

            m_Subscriptions.erase(it);
            return true;
        }

        void KLS_GameData::dispatchChange(const KLS_DATA_CHANGE& change) const
        {
            std::vector<ChangeCallback> callbacks;

            {
                std::shared_lock<std::shared_mutex> lock(m_Mutex);

                callbacks.reserve(m_Subscriptions.size());

                for (const Subscription& subscription : m_Subscriptions)
                {
                    callbacks.push_back(subscription.m_Callback);
                }
            }

            for (const ChangeCallback& callback : callbacks)
            {
                if (callback)
                {
                    callback(change);
                }
            }
        }

        void KLS_GameData::resetValues()
        {
            std::unique_lock<std::shared_mutex> lock(m_Mutex);
            m_Values.clear();
            m_ValueCount = 0;
        }

        void KLS_GameData::clearValues()
        {
            resetValues();
        }

        void KLS_GameData::clear()
        {
            std::unique_lock<std::shared_mutex> lock(m_Mutex);

            m_Values.clear();
            m_Definitions.clear();
            m_IdsByKey.clear();
            m_Subscriptions.clear();

            m_NextDataId = 1;
            m_NextSubscriptionId = 1;
            m_ValueCount = 0;
        }

        bool KLS_GameData::save(std::ostream& stream) const
        {
            std::shared_lock<std::shared_mutex> lock(m_Mutex);

            const uint32_t magic = KLS_GAME_DATA_MAGIC;
            const uint32_t version = KLS_GAME_DATA_VERSION;

            uint64_t count = 0;

            for (const auto& entry : m_Values)
            {
                const auto definitionIt = m_Definitions.find(entry.first.m_DataId);

                if (definitionIt != m_Definitions.end() && definitionIt->second.m_IsPersistent)
                {
                    ++count;
                }
            }

            if (!writeRaw(stream, magic) ||
                !writeRaw(stream, version) ||
                !writeRaw(stream, count))
            {
                return false;
            }

            for (const auto& entry : m_Values)
            {
                const auto definitionIt = m_Definitions.find(entry.first.m_DataId);

                if (definitionIt == m_Definitions.end() || !definitionIt->second.m_IsPersistent)
                {
                    continue;
                }

                const KLS_DATA_DEFINITION& definition = definitionIt->second;
                const uint8_t contextType = static_cast<uint8_t>(entry.first.m_Context.m_Type);
                const uint64_t contextId = entry.first.m_Context.m_Id;

                if (!writeString(stream, definition.m_Key) ||
                    !writeRaw(stream, contextType) ||
                    !writeRaw(stream, contextId) ||
                    !writeValue(stream, entry.second.m_Value) ||
                    !writeRaw(stream, entry.second.m_SampleSum) ||
                    !writeRaw(stream, entry.second.m_SampleCount))
                {
                    return false;
                }
            }

            return stream.good();
        }

        bool KLS_GameData::load(std::istream& stream)
        {
            struct LoadedEntry
            {
                KLS_DATA_ID m_DataId;
                KLS_DATA_CONTEXT m_Context;
                StoredValue m_Stored;
            };

            uint32_t magic = 0;
            uint32_t version = 0;
            uint64_t count = 0;

            if (!readRaw(stream, magic) ||
                !readRaw(stream, version) ||
                !readRaw(stream, count) ||
                magic != KLS_GAME_DATA_MAGIC ||
                version != KLS_GAME_DATA_VERSION ||
                count > KLS_MAX_SERIALIZED_VALUES)
            {
                return false;
            }

            std::vector<LoadedEntry> loaded;
            loaded.reserve(static_cast<size_t>(count));

            {
                std::shared_lock<std::shared_mutex> lock(m_Mutex);

                for (uint64_t i = 0; i < count; ++i)
                {
                    std::string key;
                    uint8_t contextType = 0;
                    uint64_t contextId = 0;
                    KLS_DATA_VALUE value;
                    double sampleSum = 0.0;
                    uint64_t sampleCount = 0;

                    if (!readString(stream, key) ||
                        !readRaw(stream, contextType) ||
                        !readRaw(stream, contextId) ||
                        !readValue(stream, value) ||
                        !readRaw(stream, sampleSum) ||
                        !readRaw(stream, sampleCount))
                    {
                        return false;
                    }

                    KLS_DATA_CONTEXT context{
                        static_cast<KLS_DATA_CONTEXT_TYPE>(contextType),
                        contextId
                    };

                    if (!isValidContext(context) || !std::isfinite(sampleSum))
                    {
                        return false;
                    }

                    const auto idIt = m_IdsByKey.find(key);

                    if (idIt == m_IdsByKey.end())
                    {
                        return false;
                    }

                    const auto definitionIt = m_Definitions.find(idIt->second);

                    if (definitionIt == m_Definitions.end() ||
                        !definitionIt->second.m_IsPersistent ||
                        !validateValueType(definitionIt->second, value))
                    {
                        return false;
                    }

                    LoadedEntry entry;
                    entry.m_DataId = idIt->second;
                    entry.m_Context = context;
                    entry.m_Stored.m_Value = value;
                    entry.m_Stored.m_SampleSum = sampleSum;
                    entry.m_Stored.m_SampleCount = sampleCount;

                    loaded.push_back(std::move(entry));
                }
            }

            std::unique_lock<std::shared_mutex> lock(m_Mutex);

            for (const LoadedEntry& entry : loaded)
            {
                m_Values[DataKey{ entry.m_DataId, entry.m_Context }] = entry.m_Stored;
            }

            m_ValueCount = static_cast<uint64_t>(m_Values.size());
            return true;
        }

        uint64_t KLS_GameData::getValueCount() const
        {
            std::shared_lock<std::shared_mutex> lock(m_Mutex);
            return m_ValueCount;
        }

        uint32_t KLS_GameData::getDefinitionCount() const
        {
            std::shared_lock<std::shared_mutex> lock(m_Mutex);
            return static_cast<uint32_t>(m_Definitions.size());
        }
    }
}


#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <memory>

namespace KLS
{
    namespace core
    {
        KLS_LevelManager::KLS_LevelManager()
        {}

        KLS_LevelManager::~KLS_LevelManager()
        {
            removeAllLevels();
        }

        void KLS_LevelManager::initialize()
        {
            m_ActiveLevelId = -1;
            m_NextLevelId = -1;
            m_ActiveLevel = nullptr;
        }

        bool KLS_LevelManager::create(KLS_Application* app)
        {
            m_Application = app;
            return KLS_SUCCESS;
        }

        bool KLS_LevelManager::frame(const KLS_SystemUpdateContext& context, std::string& error)
        {
            applyPendingLevelChange();
            if (m_ActiveLevel != nullptr)
            {
                return KLS_SUCCESS;
            }
            return KLS_FAILURE;
			return KLS_FAILURE;
		}

		void KLS_LevelManager::applyPendingLevelChange()
		{
            // Check whether a level switch has been requested.
            if (m_NextLevelId != -1 && m_NextLevelId != m_ActiveLevelId)
            {
                KLS_Level* newLevel = nullptr;

                // Find the requested level.
                for (KLS_Level* level : m_levels)
                {
                    if (level != nullptr && level->getId() == m_NextLevelId)
                    {
                        newLevel = level;
                        break;
                    }
                }

                // Only switch if the requested level exists.
                if (newLevel != nullptr)
                {
                    // Unload the previous active level.
                    if (m_ActiveLevel != nullptr)
                    {
                        m_ActiveLevel->deactivateSystems();
                        m_ActiveLevel->unload();
                    }

                    // Update active level.
                    m_ActiveLevel = newLevel;
                    m_ActiveLevelId = m_NextLevelId;

                    // Load the new active level.
                    m_ActiveLevel->load();
                    std::string systemError;
                    if (!m_ActiveLevel->activateSystems(systemError))
                    {
                        KLS_ERROR("Level system registration failed: {}", systemError);
                        m_Application->requestQuit();
                    }
                    m_Application->onActiveLevelChanged();
                }

                // Clear the pending level request.
//                m_NextLevelId = -1;
            }
        }

        bool KLS_LevelManager::cleanup()
        {
            removeAllLevels();

            m_ActiveLevel = nullptr;
            m_ActiveLevelId = -1;
            m_NextLevelId = -1;

            return KLS_FAILURE;
        }

        bool KLS_LevelManager::addLevel(KLS_Level* level, bool makeactive)
        {
            if (level == nullptr)
            {
                return KLS_FAILURE;
            }

            // Prevent adding the same level twice.
            for (KLS_Level* existing : m_levels)
            {
				if (existing == level || (existing != nullptr && existing->getId() == level->getId()))
                {
                    return KLS_FAILURE;
                }
            }

            m_levels.push_back(level);

            // Only switch if the requested level exists.
            if (makeactive && level != nullptr)
            {
                // Unload the previous active level.
                if (m_ActiveLevel != nullptr)
                {
                    m_ActiveLevel->deactivateSystems();
                        m_ActiveLevel->unload();
                }

                // Update active level.
                m_ActiveLevel = level;
                m_ActiveLevelId = level->getId();
				m_NextLevelId = level->getId();

                // Load the new active level.
                m_ActiveLevel->load();
                    std::string systemError;
                    if (!m_ActiveLevel->activateSystems(systemError))
                    {
                        KLS_ERROR("Level system registration failed: {}", systemError);
                        m_Application->requestQuit();
                    }
                m_Application->onActiveLevelChanged();
            }
            return KLS_SUCCESS;
        }

		bool KLS_LevelManager::saveLevelToFile(int levelId, const std::filesystem::path& path, std::string& error) const
		{
			const auto* level = getLevelById(levelId);
			if (level == nullptr) { error = "Cannot save unknown level ID"; return false; }
			if (!level->saveToFile(path, error)) return false;
			KLS_INFO("Saved level '{}' (ID {}) with {} entities to '{}'", level->getName(), levelId,
				level->getECSWorld() != nullptr ? level->getECSWorld()->getEntityCount() : 0, path.string());
			return true;
		}

		bool KLS_LevelManager::loadLevelFromFile(const std::filesystem::path& path, int levelId,
			bool makeactive, std::string& error)
		{
			error.clear();
			if (m_Application == nullptr || levelId < 0 || getLevelById(levelId) != nullptr)
			{
				error = "Cannot load level: manager is uninitialized, ID is invalid, or ID is already in use";
				return false;
			}
			std::unique_ptr<KLS_Level> level;
			if (!KLS_Level::loadFromFile(m_Application, levelId, path, level, error)) return false;
			if (!addLevel(level.get(), makeactive)) { error = "Level manager rejected the loaded level"; return false; }
			KLS_INFO("Loaded level '{}' (ID {}) with {} entities from '{}'{}", level->getName(), levelId,
				level->getECSWorld() != nullptr ? level->getECSWorld()->getEntityCount() : 0, path.string(),
				makeactive ? " and made it active" : "");
			level.release();
			return true;
		}

        bool KLS_LevelManager::removeLevel(int levelId)
        {
            for (auto it = m_levels.begin(); it != m_levels.end(); ++it)
            {
                KLS_Level* level = *it;

                if (level == nullptr || level->getId() != levelId)
                {
                    continue;
                }

                // If this is the active level, unload it first.
                if (level == m_ActiveLevel)
                {
                    level->deactivateSystems();
                    level->unload();

                    m_ActiveLevel = nullptr;
                    m_ActiveLevelId = -1;
                }

                // Cancel a pending request for this level.
                if (m_NextLevelId == levelId)
                {
                    m_NextLevelId = -1;
                }

                if (m_Application != nullptr) m_Application->forgetCameraSelectionsForLevel(levelId);

                // Cleanup before deletion.
                level->cleanup();
                delete level;

                m_levels.erase(it);
				if (m_Application != nullptr && m_ActiveLevel == nullptr) m_Application->onActiveLevelChanged();

                return KLS_SUCCESS;
            }

            return KLS_FAILURE;
        }

        bool KLS_LevelManager::removeAllLevels()
        {
            // Unload the active level first.
            if (m_ActiveLevel != nullptr)
            {
                m_ActiveLevel->deactivateSystems();
                        m_ActiveLevel->unload();
            }

            m_ActiveLevel = nullptr;
            m_ActiveLevelId = -1;
            m_NextLevelId = -1;

            // Cleanup and delete all levels.
            for (KLS_Level* level : m_levels)
            {
                if (level != nullptr)
                {
                    if (m_Application != nullptr) m_Application->forgetCameraSelectionsForLevel(level->getId());
                    level->cleanup();
                    delete level;
                }
            }

            m_levels.clear();
            if (m_Application != nullptr) m_Application->onActiveLevelChanged();
            return KLS_SUCCESS;
        }

        void KLS_LevelManager::setNextLevelId(int levelId)
        {
            m_NextLevelId = levelId;
        }

        KLS_Level* KLS_LevelManager::getActiveLevel()
        {
            return m_ActiveLevel;
        }

        KLS_Level* KLS_LevelManager::getLevelById(int levelId) const noexcept
        {
            for (KLS_Level* level : m_levels)
                if (level != nullptr && level->getId() == levelId) return level;
            return nullptr;
        }

        KLS_Level* KLS_LevelManager::getLevelAt(std::size_t index) const noexcept
        {
            return index < m_levels.size() ? m_levels[index] : nullptr;
        }

    } // namespace core
} // namespace KLS

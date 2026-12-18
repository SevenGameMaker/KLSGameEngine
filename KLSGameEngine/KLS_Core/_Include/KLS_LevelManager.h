#pragma once
#include <KLS_Core/_Include/KLS_Level.h>
#include <cstddef>

namespace KLS
{
    namespace core
    {
        class KLS_Application;

        // A level owns the scene ECS world. The active level is selected and owned by the application.
        class KLS_LevelManager
        {
        private:
			KLS_Application* m_Application = nullptr;
			std::vector<KLS_Level*> m_levels;
            int m_ActiveLevelId = -1;
			int m_NextLevelId = -1;
			KLS_Level* m_ActiveLevel = nullptr;    
        public:
            KLS_LevelManager();
			virtual ~KLS_LevelManager();
            void initialize();
            bool create(KLS_Application* app);
			bool frame(const KLS_SystemUpdateContext& context, std::string& error);
            bool cleanup();

			bool addLevel(KLS_Level* level, bool makeactive);
			bool saveLevelToFile(int levelId, const std::filesystem::path& path, std::string& error) const;
			bool loadLevelFromFile(const std::filesystem::path& path, int levelId, bool makeactive, std::string& error);
			bool removeLevel(int levelId);
            bool removeAllLevels();
			void applyPendingLevelChange();
			void setNextLevelId(int levelId);
			KLS_Level* getActiveLevel();
			KLS_Level* getLevelById(int levelId) const noexcept;
			KLS_Level* getLevelAt(std::size_t index) const noexcept;
			std::size_t getLevelCount() const noexcept { return m_levels.size(); }
			int getActiveLevelId() const noexcept { return m_ActiveLevelId; }
			int getNextLevelId() const noexcept { return m_NextLevelId; }
        };

	} // namespace core
} // namespace KLS

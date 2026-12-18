// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
#include <memory>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_Singleton class
		*
		*/

        template<typename T>
        class KLS_Singleton
        {
        public:

            static T* GetInstance()
            {
                return s_Instance.get();
            }

            static bool CreateInstance()
            {
                if (s_Instance)
                    return false;

                s_Instance = std::make_unique<T>();
                return true;
            }

            static void DestroyInstance()
            {
                s_Instance.reset();
            }

            KLS_Singleton(const KLS_Singleton&) = delete;
            KLS_Singleton& operator=(const KLS_Singleton&) = delete;

        protected:

            KLS_Singleton() = default;
            ~KLS_Singleton() = default;

        private:

            inline static std::unique_ptr<T> s_Instance = nullptr;
        };

	} // end core
} // end KLS






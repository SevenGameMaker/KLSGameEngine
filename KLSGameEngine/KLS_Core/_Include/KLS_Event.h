// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		/*
		* KLS_Event
		* internal structs contain event specific data members
		*/
		struct KLS_Event
		{
			KLS_EVENT_TYPE	EventType;
			int				FromID = 0;
			std::string		FromName = "default";

			struct KLS_Event_System
			{
				KLS_EVENT_SYSTEM	EventType;
				int64_t				wParam;
				int64_t				lParam;
				int					data0;
				int					data1;
			};

			struct KLS_Event_Keyboard
			{
				bool	KeyDown;
				int		Key;
				int		Scancode;
			};

			struct KLS_Event_Text
			{
				uint32_t Character = 0;
				bool IsUTF16 = false;
			};

			struct KLS_Event_Mouse
			{
				KLS_EVENT_MOUSE	EventType;

				int		X;
				int		Y;
				int		Wheel;
				bool	Shift;
				bool	Control;
				bool	LButton;
				bool	MButton;
				bool	RButton;
			};

			struct KLS_Event_Game
			{
				KLS_EVENT_GAME	EventType;
			};

			KLS_Event_System	System;
			KLS_Event_Keyboard	Keyboard;
			KLS_Event_Mouse		Mouse;
			KLS_Event_Game		Game;
			KLS_Event_Text		Text;
		};

	} // namespace core
} // namespace KLS
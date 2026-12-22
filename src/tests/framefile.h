/* one record of frames.bin (framedump.c -> frameshot.c) */
#pragma once
typedef struct FrameRec { char name[32]; UiFrame f; wchar_t section[UIS_COUNT][32]; } FrameRec;

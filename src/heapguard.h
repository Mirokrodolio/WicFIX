/* guard for the game's memory pool */
#pragma once
int HeapGuard_Install(void);         /* before the game's first instruction */
void HeapGuard_Frame(void);          /* main thread: what was found goes to the log */
int HeapGuard_Count(void);

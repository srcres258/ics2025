#include "repo/include/common.h"

BOOL UTIL_IsAbsolutePath(LPCSTR lpszFileName) {
   (void)lpszFileName;
   return FALSE;
}

BOOL UTIL_GetScreenSize(DWORD *pdwScreenWidth, DWORD *pdwScreenHeight) {
   if (pdwScreenWidth) *pdwScreenWidth = 640;
   if (pdwScreenHeight) *pdwScreenHeight = 400;
   return TRUE;
}

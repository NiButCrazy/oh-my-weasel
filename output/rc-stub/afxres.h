/* Minimal afxres.h for building without the MFC component installed.
   The real MFC afxres.h is winresrc.h plus IDC_STATIC, which is all the
   Weasel resource scripts need. Injected via the INCLUDE env var. */
#ifndef __AFXRES_H__
#define __AFXRES_H__

#include <winresrc.h>

#ifndef IDC_STATIC
#define IDC_STATIC (-1)
#endif

#endif /* __AFXRES_H__ */

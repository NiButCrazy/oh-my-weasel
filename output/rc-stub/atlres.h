/* Minimal atlres.h for ATL-only installs that ship atlres.rc without the
   atlres.h wrapper. Provides the resource constants used by the Weasel
   resource scripts. Injected via the INCLUDE env var. */
#ifndef __ATLRES_H__
#define __ATLRES_H__

#include <winresrc.h>

#ifndef IDC_STATIC
#define IDC_STATIC (-1)
#endif

#endif /* __ATLRES_H__ */

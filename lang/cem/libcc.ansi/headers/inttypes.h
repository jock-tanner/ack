/*
 * inttypes.h - format macros for the integer types of <stdint.h> (C99 7.8)
 *
 * Only the macros; imaxabs, imaxdiv, strtoimax and the like are not there.
 */
/* $Id$ */

#ifndef _INTTYPES_H
#define _INTTYPES_H

#include <stdint.h>

#if _EM_WSIZE == 4
#define __PRI32 ""
#else
#define __PRI32 "l"
#endif
#if _EM_LSIZE == 8
#define __PRI64 "l"
#else
#define __PRI64 "ll"
#endif
#if _EM_LSIZE == 8 || _EM_LLSIZE == 8
#define __PRIMAX __PRI64
#else
#define __PRIMAX __PRI32
#endif
#if _EM_PSIZE == 2
#define __PRIPTR ""
#define __SCNPTR "h"
#else
#define __PRIPTR __PRI32
#define __SCNPTR __PRI32
#endif

#define PRId8 "d"
#define SCNd8 "hh" "d"
#define PRIi8 "i"
#define SCNi8 "hh" "i"
#define PRIo8 "o"
#define SCNo8 "hh" "o"
#define PRIu8 "u"
#define SCNu8 "hh" "u"
#define PRIx8 "x"
#define SCNx8 "hh" "x"
#define PRIX8 "X"
#define SCNX8 "hh" "X"

#define PRIdLEAST8 "d"
#define SCNdLEAST8 "hh" "d"
#define PRIiLEAST8 "i"
#define SCNiLEAST8 "hh" "i"
#define PRIoLEAST8 "o"
#define SCNoLEAST8 "hh" "o"
#define PRIuLEAST8 "u"
#define SCNuLEAST8 "hh" "u"
#define PRIxLEAST8 "x"
#define SCNxLEAST8 "hh" "x"
#define PRIXLEAST8 "X"
#define SCNXLEAST8 "hh" "X"

#define PRIdFAST8 "d"
#define SCNdFAST8 "hh" "d"
#define PRIiFAST8 "i"
#define SCNiFAST8 "hh" "i"
#define PRIoFAST8 "o"
#define SCNoFAST8 "hh" "o"
#define PRIuFAST8 "u"
#define SCNuFAST8 "hh" "u"
#define PRIxFAST8 "x"
#define SCNxFAST8 "hh" "x"
#define PRIXFAST8 "X"
#define SCNXFAST8 "hh" "X"

#define PRId16 "d"
#define SCNd16 "h" "d"
#define PRIi16 "i"
#define SCNi16 "h" "i"
#define PRIo16 "o"
#define SCNo16 "h" "o"
#define PRIu16 "u"
#define SCNu16 "h" "u"
#define PRIx16 "x"
#define SCNx16 "h" "x"
#define PRIX16 "X"
#define SCNX16 "h" "X"

#define PRIdLEAST16 "d"
#define SCNdLEAST16 "h" "d"
#define PRIiLEAST16 "i"
#define SCNiLEAST16 "h" "i"
#define PRIoLEAST16 "o"
#define SCNoLEAST16 "h" "o"
#define PRIuLEAST16 "u"
#define SCNuLEAST16 "h" "u"
#define PRIxLEAST16 "x"
#define SCNxLEAST16 "h" "x"
#define PRIXLEAST16 "X"
#define SCNXLEAST16 "h" "X"

#define PRIdFAST16 "d"
#define SCNdFAST16 "h" "d"
#define PRIiFAST16 "i"
#define SCNiFAST16 "h" "i"
#define PRIoFAST16 "o"
#define SCNoFAST16 "h" "o"
#define PRIuFAST16 "u"
#define SCNuFAST16 "h" "u"
#define PRIxFAST16 "x"
#define SCNxFAST16 "h" "x"
#define PRIXFAST16 "X"
#define SCNXFAST16 "h" "X"

#define PRId32 __PRI32 "d"
#define SCNd32 __PRI32 "d"
#define PRIi32 __PRI32 "i"
#define SCNi32 __PRI32 "i"
#define PRIo32 __PRI32 "o"
#define SCNo32 __PRI32 "o"
#define PRIu32 __PRI32 "u"
#define SCNu32 __PRI32 "u"
#define PRIx32 __PRI32 "x"
#define SCNx32 __PRI32 "x"
#define PRIX32 __PRI32 "X"
#define SCNX32 __PRI32 "X"

#define PRIdLEAST32 __PRI32 "d"
#define SCNdLEAST32 __PRI32 "d"
#define PRIiLEAST32 __PRI32 "i"
#define SCNiLEAST32 __PRI32 "i"
#define PRIoLEAST32 __PRI32 "o"
#define SCNoLEAST32 __PRI32 "o"
#define PRIuLEAST32 __PRI32 "u"
#define SCNuLEAST32 __PRI32 "u"
#define PRIxLEAST32 __PRI32 "x"
#define SCNxLEAST32 __PRI32 "x"
#define PRIXLEAST32 __PRI32 "X"
#define SCNXLEAST32 __PRI32 "X"

#define PRIdFAST32 __PRI32 "d"
#define SCNdFAST32 __PRI32 "d"
#define PRIiFAST32 __PRI32 "i"
#define SCNiFAST32 __PRI32 "i"
#define PRIoFAST32 __PRI32 "o"
#define SCNoFAST32 __PRI32 "o"
#define PRIuFAST32 __PRI32 "u"
#define SCNuFAST32 __PRI32 "u"
#define PRIxFAST32 __PRI32 "x"
#define SCNxFAST32 __PRI32 "x"
#define PRIXFAST32 __PRI32 "X"
#define SCNXFAST32 __PRI32 "X"

#if _EM_LSIZE == 8 || _EM_LLSIZE == 8
#define PRId64 __PRI64 "d"
#define SCNd64 __PRI64 "d"
#define PRIi64 __PRI64 "i"
#define SCNi64 __PRI64 "i"
#define PRIo64 __PRI64 "o"
#define SCNo64 __PRI64 "o"
#define PRIu64 __PRI64 "u"
#define SCNu64 __PRI64 "u"
#define PRIx64 __PRI64 "x"
#define SCNx64 __PRI64 "x"
#define PRIX64 __PRI64 "X"
#define SCNX64 __PRI64 "X"
#endif

#if _EM_LSIZE == 8 || _EM_LLSIZE == 8
#define PRIdLEAST64 __PRI64 "d"
#define SCNdLEAST64 __PRI64 "d"
#define PRIiLEAST64 __PRI64 "i"
#define SCNiLEAST64 __PRI64 "i"
#define PRIoLEAST64 __PRI64 "o"
#define SCNoLEAST64 __PRI64 "o"
#define PRIuLEAST64 __PRI64 "u"
#define SCNuLEAST64 __PRI64 "u"
#define PRIxLEAST64 __PRI64 "x"
#define SCNxLEAST64 __PRI64 "x"
#define PRIXLEAST64 __PRI64 "X"
#define SCNXLEAST64 __PRI64 "X"
#endif

#if _EM_LSIZE == 8 || _EM_LLSIZE == 8
#define PRIdFAST64 __PRI64 "d"
#define SCNdFAST64 __PRI64 "d"
#define PRIiFAST64 __PRI64 "i"
#define SCNiFAST64 __PRI64 "i"
#define PRIoFAST64 __PRI64 "o"
#define SCNoFAST64 __PRI64 "o"
#define PRIuFAST64 __PRI64 "u"
#define SCNuFAST64 __PRI64 "u"
#define PRIxFAST64 __PRI64 "x"
#define SCNxFAST64 __PRI64 "x"
#define PRIXFAST64 __PRI64 "X"
#define SCNXFAST64 __PRI64 "X"
#endif

#define PRIdMAX __PRIMAX "d"
#define SCNdMAX __PRIMAX "d"
#define PRIiMAX __PRIMAX "i"
#define SCNiMAX __PRIMAX "i"
#define PRIoMAX __PRIMAX "o"
#define SCNoMAX __PRIMAX "o"
#define PRIuMAX __PRIMAX "u"
#define SCNuMAX __PRIMAX "u"
#define PRIxMAX __PRIMAX "x"
#define SCNxMAX __PRIMAX "x"
#define PRIXMAX __PRIMAX "X"
#define SCNXMAX __PRIMAX "X"

#define PRIdPTR __PRIPTR "d"
#define SCNdPTR __SCNPTR "d"
#define PRIiPTR __PRIPTR "i"
#define SCNiPTR __SCNPTR "i"
#define PRIoPTR __PRIPTR "o"
#define SCNoPTR __SCNPTR "o"
#define PRIuPTR __PRIPTR "u"
#define SCNuPTR __SCNPTR "u"
#define PRIxPTR __PRIPTR "x"
#define SCNxPTR __SCNPTR "x"
#define PRIXPTR __PRIPTR "X"
#define SCNXPTR __SCNPTR "X"

#endif

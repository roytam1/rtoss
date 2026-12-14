#ifndef _GMBXWC_NORM_H_
#define _GMBXWC_NORM_H_

#include "gmbxwc.h"

/* Unicode normalization forms for NormalizeUTF16(). Pass exactly one. */
#define GMBXWC_NFC  1UL
#define GMBXWC_NFD  2UL
#define GMBXWC_NFKC 4UL
#define GMBXWC_NFKD 8UL

typedef struct GmbxwcNormalizer GmbxwcNormalizer;

/* Accepts a packed 'CPLZ' NORM.DAT or a plain NORM blob. The context owns a
   decompressed copy when the input is packed. Returns NULL on bad input. */
GMBXWC_API GmbxwcNormalizer* InitUnicodeNormalizer(const unsigned char* blob);
GMBXWC_API void FreeUnicodeNormalizer(GmbxwcNormalizer* norm);

/* Two-pass sizing like the code page API: call with dest = NULL (dest_max is
   ignored) to get the number of wchar_t units, then call again with a buffer.
   Returns the units written, or the required size for the NULL query; 0 on
   invalid arguments, an unknown form, or allocation failure. */
GMBXWC_API unsigned long NormalizeUTF16(const GmbxwcNormalizer* norm,
                                        const wchar_t* src, unsigned long src_len,
                                        unsigned long form,
                                        wchar_t* dest, unsigned long dest_max);

/* DLL glue (gmbxwc_dll.c / gmbxwc_ext.c): create a normalizer from the
   embedded 'NORM' resource / bundle record. NULL when unavailable. */
GMBXWC_API GmbxwcNormalizer* CodePage_CreateNormalizer(void);

#endif /* _GMBXWC_NORM_H_ */

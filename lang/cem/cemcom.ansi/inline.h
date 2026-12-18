#ifndef INLINE_H_
#define INLINE_H_

/* Inlining of small functions (see inline.c) */

struct decspecs;
struct declarator;
struct expr;
struct idf;

void inl_begin(struct decspecs* ds, struct declarator* dc);
void inl_stmt(void);
void inl_decl(void);
void inl_return(struct expr* expr);
void inl_exprstmt(struct expr* expr);
void inl_end(struct idf* idf);
void inl_expand(struct expr** expp);
void inl_defer_begin(struct decspecs* ds, struct idf* idf);
void inl_defer_end(void);
void inl_defer_flush(void);

#endif

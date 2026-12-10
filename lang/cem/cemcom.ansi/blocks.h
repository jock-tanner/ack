/*  Copyright (c) 2019 ACK Project.
 *  See the copyright notice in the ACK home directory,
 *  in the file "Copyright".
 *
 *  Created on: 2019-02-06
 *
 */
#ifndef BLOCKS_H_
#define BLOCKS_H_

#include "parameters.h"
#include "arith.h"

int suitable_sz(arith sz, int al);
/* an object of the type tp is in the stack space */
#define STK(tp) (((tp)->tp_typequal & TQ_STACK) != 0)

void ind_load(arith sz, int stk);
void ind_store(arith sz, int stk);
void store_block(arith sz, int al, int stk);
void load_block(arith sz, int al, int stk);
void copy_block(arith sz, int al, int dststk, int srcstk);
void copy_loop(arith sz, arith src, arith dst, int srcstk, int dststk);

#endif /* BLOCKS_H_ */

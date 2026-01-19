define i1 @src(i32 %0, ptr writeonly captures(none) initializes((0, 1)) %p) local_unnamed_addr #0 {
common.ret1:
  %.lobit = lshr i32 %0, 31
  %1 = trunc nuw i32 %.lobit to i1
  %2 = icmp slt i32 %0, 0
  %not. = xor i1 %1, true
  %common.ret1.op = select i1 %not., i1 %2, i1 false
  store i32 %.lobit, ptr %p, align 1
  ret i1 %common.ret1.op
}
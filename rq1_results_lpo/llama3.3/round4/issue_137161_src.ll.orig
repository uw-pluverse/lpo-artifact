define dso_local range(i32 0, 64) i32 @src(i64 noundef %0) local_unnamed_addr #0 {
  %2 = trunc i64 %0 to i32
  %3 = lshr i64 %0, 32
  %4 = trunc nuw i64 %3 to i32
  %5 = icmp eq i32 %4, 0
  %6 = select i1 %5, i32 %2, i32 0
  %7 = or i32 %6, %4
  %8 = tail call range(i32 0, 33) i32 @llvm.ctlz.i32(i32 %7, i1 true)
  %9 = select i1 %5, i32 32, i32 0
  %10 = or disjoint i32 %8, %9
  ret i32 %10
}
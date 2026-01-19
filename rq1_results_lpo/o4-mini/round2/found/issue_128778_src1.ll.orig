define dso_local i1 @src(i64 %0) local_unnamed_addr #0 {
  %2 = trunc i64 %0 to i1
  %3 = and i64 %0, 256
  %4 = icmp eq i64 %3, 0
  %5 = xor i1 %2, true
  %6 = and i1 %4, %5
  ret i1 %6
}
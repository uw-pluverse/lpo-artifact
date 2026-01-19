define i32 @src(i32 %0, i1 zeroext %1) {
  %3 = zext i1 %1 to i32
  %4 = icmp ule i32 %0, %3
  %5 = zext i1 %4 to i32
  %6 = icmp ule i32 %0, %5
  %7 = zext i1 %6 to i32
  ret i32 %7
}
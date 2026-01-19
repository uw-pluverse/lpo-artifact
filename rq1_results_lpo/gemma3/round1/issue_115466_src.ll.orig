define i1 @src(i16 %v19, i64 %v20) {
entry:
  %0 = trunc i64 %v20 to i32
  %conv2 = and i32 %0, 65535
  %conv3 = zext i16 %v19 to i32
  %cmp = icmp ugt i32 %conv2, %conv3
  ret i1 %cmp
}
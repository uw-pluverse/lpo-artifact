
define i64 @src(i64 %a) {
  %shl = shl i64 %a, 5
  %add1 = add i64 %shl, 32
  ret i64 %add1
}

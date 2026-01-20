
define i128 @src(i32 noundef %x) {
entry:
  %0 = sext i32 %x to i128
  ret i128 %0
}

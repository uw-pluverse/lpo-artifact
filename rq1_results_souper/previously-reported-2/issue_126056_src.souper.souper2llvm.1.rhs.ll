; cost = 2

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i128 @fun(i32 %0) {
entry:
  %1 = sext i32 %0 to i128
  %2 = and i128 -18446744073709551616, %1
  ret i128 %2
}

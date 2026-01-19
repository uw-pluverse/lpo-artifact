; cost = 5

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i32 @fun(i64 %0) {
entry:
  %1 = add i64 -1, %0
  %2 = xor i64 -1, %0
  %3 = and i64 %1, %2
  %4 = lshr i64 %3, 63
  %5 = trunc i64 %4 to i32
  ret i32 %5
}

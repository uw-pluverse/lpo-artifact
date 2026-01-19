; cost = 2

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i64 @fun(i64 %0) {
entry:
  %1 = shl i64 %0, 5
  %2 = add i64 32, %1
  ret i64 %2
}

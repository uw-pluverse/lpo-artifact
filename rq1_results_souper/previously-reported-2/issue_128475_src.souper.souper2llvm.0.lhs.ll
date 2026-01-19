; cost = 3

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i32 @fun(i32 %0) {
entry:
  %1 = add i32 63, %0
  %2 = and i32 63, %1
  %3 = xor i32 63, %2
  ret i32 %3
}

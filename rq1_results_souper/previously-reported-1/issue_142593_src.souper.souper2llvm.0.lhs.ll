; cost = 3

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i32 %0) {
entry:
  %1 = lshr i32 %0, 31
  %2 = trunc i32 %1 to i1
  %3 = xor i1 true, %2
  ret i1 %3
}

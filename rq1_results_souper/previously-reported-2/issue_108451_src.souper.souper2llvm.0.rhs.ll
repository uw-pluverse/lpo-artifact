; cost = 1

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i32 @fun(i32 %0, i32 %1) {
entry:
  %2 = add i32 %0, %1
  ret i32 %2
}

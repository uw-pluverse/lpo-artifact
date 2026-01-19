; cost = 2

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i32 @fun(i32 %0) {
entry:
  %1 = sub i32 0, %0
  %2 = and i32 63, %1
  ret i32 %2
}

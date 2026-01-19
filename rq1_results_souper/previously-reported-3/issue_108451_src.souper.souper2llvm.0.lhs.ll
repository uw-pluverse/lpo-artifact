; cost = 3

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i32 @fun(i32 %0, i32 %1) {
entry:
  %2 = sub i32 %0, %1
  %3 = mul i32 2, %1
  %4 = add i32 %2, %3
  ret i32 %4
}

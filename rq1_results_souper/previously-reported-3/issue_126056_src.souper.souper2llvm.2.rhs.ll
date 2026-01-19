; cost = 1

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i128 @fun(i32 %0) {
entry:
  %1 = sext i32 %0 to i128
  ret i128 %1
}

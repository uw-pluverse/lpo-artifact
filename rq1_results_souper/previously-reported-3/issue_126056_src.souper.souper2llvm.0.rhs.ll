; cost = 2

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i128 @fun(i32 %0) {
entry:
  %1 = sext i32 %0 to i128
  %2 = lshr i128 %1, 64
  ret i128 %2
}

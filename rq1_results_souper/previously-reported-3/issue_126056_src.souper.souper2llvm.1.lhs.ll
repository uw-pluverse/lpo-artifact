; cost = 4

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i128 @fun(i32 %0) {
entry:
  %1 = ashr i32 %0, 31
  %2 = sext i32 %1 to i64
  %3 = zext i64 %2 to i128
  %4 = shl nuw i128 %3, 64
  ret i128 %4
}

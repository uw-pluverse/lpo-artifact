; cost = 2

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i32 @fun(i64 %0) {
entry:
  %1 = icmp eq i64 0, %0
  %2 = zext i1 %1 to i32
  ret i32 %2
}

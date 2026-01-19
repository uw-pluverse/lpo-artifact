; cost = 2

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i32 %0, i1 %1) {
entry:
  %2 = zext i1 %1 to i32
  %3 = icmp ule i32 %0, %2
  ret i1 %3
}

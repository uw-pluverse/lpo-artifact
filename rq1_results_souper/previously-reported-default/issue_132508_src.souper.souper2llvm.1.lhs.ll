; cost = 5

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i32 @fun(i32 %0, i1 %1) {
entry:
  %2 = zext i1 %1 to i32
  %3 = icmp ule i32 %0, %2
  %4 = zext i1 %3 to i32
  %5 = icmp ule i32 %0, %4
  %6 = zext i1 %5 to i32
  ret i32 %6
}

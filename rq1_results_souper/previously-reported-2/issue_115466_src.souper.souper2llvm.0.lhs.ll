; cost = 4

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i64 %0, i16 %1) {
entry:
  %2 = zext i16 %1 to i32
  %3 = trunc i64 %0 to i32
  %4 = and i32 65535, %3
  %5 = icmp ult i32 %2, %4
  ret i1 %5
}

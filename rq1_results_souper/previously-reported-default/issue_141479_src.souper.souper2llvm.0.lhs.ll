; cost = 5

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i32 %0, i32 %1) {
entry:
  %2 = xor i32 -1, %0
  %3 = icmp ult i32 %2, %1
  %4 = xor i32 -1, %1
  %5 = icmp ule i32 %0, %4
  %6 = and i1 %3, %5
  ret i1 %6
}

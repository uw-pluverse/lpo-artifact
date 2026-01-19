; cost = 7

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i32 %0) {
entry:
  %1 = lshr i32 %0, 31
  %2 = trunc i32 %1 to i1
  %3 = xor i1 true, %2
  %4 = icmp slt i32 %0, 0
  %5 = select i1 %3, i1 %4, i1 false
  ret i1 %5
}

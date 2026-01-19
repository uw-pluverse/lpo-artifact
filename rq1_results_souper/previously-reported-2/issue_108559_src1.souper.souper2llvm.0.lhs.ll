; cost = 3

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i8 %0, i8 %1, i8 %2) {
entry:
  %3 = udiv exact i8 %0, %1
  %4 = udiv exact i8 %2, %1
  %5 = icmp eq i8 %3, %4
  ret i1 %5
}

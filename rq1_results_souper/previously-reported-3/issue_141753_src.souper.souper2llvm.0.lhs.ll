; cost = 3

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i8 %0) {
entry:
  %1 = add nsw i8 -1, %0
  %2 = and i8 -3, %1
  %3 = icmp eq i8 0, %2
  ret i1 %3
}

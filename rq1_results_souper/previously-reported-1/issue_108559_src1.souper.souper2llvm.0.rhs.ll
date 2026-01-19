; cost = 1

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i8 %0, i8 %1, i8 %2) {
entry:
  %3 = icmp eq i8 %0, %2
  ret i1 %3
}

; cost = 3

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i8 %0, i8 %1) {
entry:
  %2 = sub i8 2, %1
  %3 = icmp eq i8 %0, %2
  %4 = freeze i1 %3
  ret i1 %4
}

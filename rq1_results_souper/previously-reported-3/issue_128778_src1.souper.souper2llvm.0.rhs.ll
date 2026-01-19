; cost = 3

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i64 %0) {
entry:
  %1 = and i64 -258, %0
  %2 = icmp eq i64 %0, %1
  %3 = freeze i1 %2
  ret i1 %3
}

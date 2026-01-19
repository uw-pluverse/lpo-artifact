; cost = 5

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i64 %0) {
entry:
  %1 = trunc i64 %0 to i1
  %2 = xor i1 true, %1
  %3 = and i64 256, %0
  %4 = icmp eq i64 0, %3
  %5 = and i1 %2, %4
  ret i1 %5
}

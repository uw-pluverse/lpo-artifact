; cost = 2

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i64 %0, i16 %1) {
entry:
  %2 = trunc i64 %0 to i16
  %3 = icmp ult i16 %1, %2
  ret i1 %3
}

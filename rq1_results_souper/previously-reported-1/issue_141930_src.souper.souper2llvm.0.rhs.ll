; cost = 1

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i16 %0) {
entry:
  %1 = icmp ult i16 -4096, %0
  ret i1 %1
}

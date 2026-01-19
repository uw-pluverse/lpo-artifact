; cost = 1

; ModuleID = 'souper.ll'
source_filename = "souper.ll"

define i1 @fun(i32 %0) {
entry:
  %1 = icmp ult i32 %0, -2147483648
  ret i1 %1
}

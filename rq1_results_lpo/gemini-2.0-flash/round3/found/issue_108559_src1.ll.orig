define i1 @src(i8 %x1, i8 %x2, i8 %y) {
  %div1 = udiv exact i8 %x1, %y
  %div2 = udiv exact i8 %x2, %y
  %ret = icmp eq i8 %div1, %div2
  ret i1 %ret
}
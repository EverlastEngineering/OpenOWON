the steps modal works well enough, but i keep clicking the range button anticipating it will be like clicking "ok" but in fact, it changes the range of the steps selection.

Looking closer at the steps ranges, they overlap by two values, so there is actually only six overall values. 

I propose we put all 6 into a single step modal. at that point, the Threshold doesn't need a Range function either, so the range can return to being the exit button instead of changing the range of the threshold. it is currently solely a change of the UI when Range is "changed" so it's much simpler without a range change at all, I anticipate.

So the Steps modal should have six selection:
100V
10V
1V
100mV
10mV
1mV

When the step modal is open, up / down work and range becomes up / down and ok. When you click ok, "focus" should return to the Thres so that the user knows up / down will again edit the Thres. When a user presses Range while Thres is selected, it acts the same as the Back button on F5.

As much as I love the UI around the up, down and Range buttons, they interfere with the graph as well, and we won't need them. I propose we keep them in the code for future use if needed, but remove them from these screens.
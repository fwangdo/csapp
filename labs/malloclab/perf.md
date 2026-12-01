# performance in different versions

## naive internal free lists

```
Results for mm malloc:
trace  valid  util     ops      secs      Kops
 0       yes   99%    5694  0.003949      1442
 1       yes   99%    5848  0.003124      1872
 2       yes   99%    6648  0.005484      1212
 3       yes  100%    5380  0.003816      1410
 4       yes   66%   14400  0.000062    233766
 5       yes   92%    4800  0.003348      1434
 6       yes   92%    4800  0.003099      1549
 7       yes   55%   12000  0.083348       144
 8       yes   51%   24000  0.147746       162
 9       yes   27%   14401  0.031534       457
10       yes   34%   14401  0.001114     12927
Total          74%  112372  0.286623       392

Perf index = 44 (util) + 26 (thru) = 71/100
```

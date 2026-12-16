"""Run from project root with Python 3 and reportlab installed."""
from pathlib import Path
from reportlab.pdfgen.canvas import Canvas
from reportlab.lib.utils import simpleSplit
import csv, statistics

base = Path("results/benchmarks/run_20261216_134733")
data = {}
for a in ("0.25","0.50","0.75","1.00"):
    with (base/a/"performance_analysis.csv").open() as f:
        rows=list(csv.DictReader(f))
    assert len(rows)==18
    for r in rows:
        key=(a,int(r["Width"]),r["Implementation"],int(r["Workers"]))
        assert key not in data and float(r["Alpha"])==float(a)
        assert r["Correctness"]==("REFERENCE" if key[2]=="Sequential" else "PASS")
        t=statistics.median(float(r[f"Run{i}_ms"]) for i in range(1,8))
        assert abs(t-float(r["Median_execution_ms"]))<0.001
        data[key]=r
def val(w,m,n=1,a="1.00",field="Median_execution_ms"):
    return float(data[a,w,m,n][field])
for (a,w,m,n),r in data.items():
    s=val(w,"Sequential",1,a)/val(w,m,n,a)
    assert abs(s-float(r["Speedup_x"]))<0.001
    assert abs(100*s/n-float(r["Efficiency_percent"]))<0.01
print("Validated",len(data),"measurements",base)
ids="23P0038 23P0240 23P0213 23P0065 23P0233 23P0228".split()
output="report/Parallel_Low_Pass_Filter.pdf"
c=Canvas(output,pagesize=(595,842))
c.setTitle("Parallel low-pass filtering | HPC Fall 2026")
ink="#142F46"
teal="#00796E"
def text(x,y,s,size=11,b=False,color=ink):
    c.setFont("Helvetica-Bold" if b else "Helvetica",size)
    c.setFillColor(color)
    c.drawString(x,y,str(s))
def page(i,title):
    if i>1:c.showPage()
    text(40,795,"HIGH PERFORMANCE COMPUTING     /     FALL 2026                                      PROJECT 01",10,True,teal)
    text(40,745,title,26,True)
    c.setStrokeColor(teal)
    c.line(40,778,555,778)
    c.line(40,48,555,48)
    text(40,29,"PARALLEL LOW-PASS FILTER     /     16 DEC 2026",9,True,teal)
    text(525,29,f"0{i} / 04",9,True)
def para(y,s):
    for line in simpleSplit(s,"Helvetica",11,513):
        text(40,y,line)
        y-=15
    assert y>49,y
    return y-10
def section(y,t,s):
    text(40,y,t,14,True,teal)
    return para(y-21,s)
def table(y,cols,rows):
    for j,row in enumerate(rows):
        c.setFillColor(ink if not j else "#E9F4F2" if j%2 else "#F4F7FA")
        c.rect(40,y-7,515,22,fill=1,stroke=0)
        for x,v in zip(cols,row):
            text(x,y,v,10,j==0,"white" if not j else ink)
        y-=22
    return y-13
def pic(x,y,w,p,label):
    c.drawImage(str(p),x,y,w,w,mask="auto")
    text(x,y-16,label,10,True)
ex=Path("results/examples")
text(40,787,"HIGH PERFORMANCE COMPUTING     /     FALL 2026",12,True,teal)
c.setStrokeColor(teal)
c.line(40,765,555,765)
text(40,700,"Parallel Low-Pass Filter",34,True)
text(40,667,"Sequential, OpenMP and MPI image blurring",16)
text(40,580,"TEAM 21",16,True,teal)
members=["Ahmed Walid Elsayed Zahran","Seif Tamer Safwat Abdelsalam",
         "Adel Waheed Mohamed Sayed","Abdelrahman Khaled Gaber",
         "Ali Ashraf Hamdy","Asaad Ramzy Asaad"]
for i,name in enumerate(members):
    y=534-42*i
    text(40,y,name,14)
    if ids:
        text(441,y,ids[i],13,True)
    c.setStrokeColor("#DAE8E7")
    c.line(40,y-13,555,y-13)
text(40,222,"INSTRUCTOR / TA",12,True,teal)
text(40,192,"Eng. Malak Madkour / Eng. Siveen",15)
text(40,64,"PROJECT 01     /     16 DECEMBER 2026",10,True,teal)
c.showPage()
page(1,"Parallel low-pass filtering")
para(712,"We compared a serial RGB box filter with shared-memory OpenMP and distributed-memory MPI implementations. Each version accepts an odd kernel width and an adjustable blur strength.")
pic(40,430,249,"data/input/sample.png","Input   /   512 x 512 pixels")
pic(306,430,249,ex/"strength_1.00.png","Output   /   3 x 3 mean at full strength")
y=section(373,"Pixel calculation","For each RGB channel, average the K x K neighborhood. Replicate the nearest edge pixel outside the image. Blend the mean with the original channel, round to the nearest byte and preserve the original transparency. The strength parameter a is independent of the PNG alpha channel.")
text(60,y-4,"Output = round((1 - a) x original + a x neighborhood mean)",13,True,teal)
y=section(y-39,"Sequential and OpenMP","The serial loop computes each output pixel from immutable input. OpenMP assigns contiguous blocks of rows using static scheduling. Each thread writes its own output rows, so the inner loops need no locks. Both versions pad the top and bottom and clamp horizontal coordinates.")
y=section(y,"MPI row decomposition","Rank 0 broadcasts settings and distributes rows with Scatterv. Each rank exchanges K / 2 rows (rounded down) with adjacent ranks using Sendrecv. Only the outer ranks replicate the vertical image edges. Gatherv reconstructs the output. With multiple ranks, even the smallest partition must contain at least a halo's worth of rows.")
page(2,"Adjustable strength and correctness")
para(710,"The first row holds kernel width constant. The second row holds strength at 1.00. Each panel uses the same source image so the effect of each control can be seen separately.")
for j,a in enumerate(("0","0.25","0.50","0.75","1.00")):
    pic(40+j*105,566,95,ex/f"strength_{a}.png","a = "+a)
for j,k in enumerate((3,5,9)):
    pic(40+j*175,349,165,ex/("strength_1.00.png" if k==3 else f"kernel_{k}.png"),f"{k} x {k} kernel")
y=section(300,"How the two controls differ","At zero strength, the original pixels are unchanged. Intermediate strengths retain part of the original detail. Increasing the kernel expands the sampled neighborhood and softens fine features over a wider area. A 1 x 1 kernel is an identity operation.")
y=section(y,"Tests against the sequential reference","Both parallel implementations ran on 37 x 53, 512 x 512, 517 x 513 and 1024 x 1024 inputs with 1, 2, 4 and 8 workers. All 160 comparisons matched byte for byte. The five cases used (K, a) pairs (3, 1), (5, 0.50), (7, 0.75), (9, 1) and (3, 0). Uneven heights exercise MPI partition boundaries.")
section(y,"Additional checks","Serial tests covered known pixel values, identity, invalid kernels and invalid strength. The application produced identical PNGs in all three modes for each of the five strengths above with four parallel workers. The OpenMP test also rejected a nonexistent input path.")

page(3,"Scaling at full strength")
y=para(711,"Debian 12 in Docker Desktop on Windows, Intel Core i7-12700H, 20 visible logical CPUs, GCC 12.2, C++17 -O2, GNU OpenMP and MPICH 4.0.2. All ranks ran on one host. No explicit CPU pinning. These measurements describe this environment only.")
y=para(y,"Each configuration used a 3 x 3 kernel, one warm-up and seven timed calls. Medians exclude file I/O and process startup. MPI uses the slowest rank per call, excluding the timing reduction. Speedup = serial median / parallel median. Efficiency = 100 x speedup / workers.")
rows=[["Method","Workers","512 ms","Speedup","Eff. %","1024 ms","Speedup","Eff. %"]]
for m in ("Sequential","OpenMP","MPI"):
    for n in ([1] if m=="Sequential" else [1,2,4,8]):
        row=[m,n]
        for w in (512,1024):
            r=data["1.00",w,m,n]
            row.extend([f"{float(r['Median_execution_ms']):.3f}",f"{float(r['Speedup_x']):.2f}x",f"{float(r['Efficiency_percent']):.1f}"])
        rows.append(row)
y=table(y-5,[47,124,187,245,304,358,422,489],rows)
y=section(y,"Worker count and image size","At 512 x 512, four workers gave the lowest median for each parallel method. Eight OpenMP threads nearly doubled the four-thread time. At 1024 x 1024, eight threads trimmed the OpenMP time by about 5%. Four MPI ranks were marginally faster than eight. The small difference warrants repeat runs before choosing between them.")
y=section(y,"OpenMP utilization and load balance","All timed image heights divide evenly across the tested worker counts. At eight workers, each gets 64 or 128 rows. Each pixel requires the same loop count. OpenMP efficiency still drops from 84.2% at four threads to 44.4% at eight on the larger image. Efficiency is a scaling measure, not a CPU utilization reading. Serial padding, team startup, waiting at the final barrier and competition for memory can reduce it. Per-thread idle time was not instrumented.")
section(y,"Uneven inputs","For 513 rows and eight MPI ranks, one rank gets 65 rows and seven get 64. The last rank to finish can delay the collective. Runtime scheduling can also cause differences even with equal row counts.")
page(4,"Communication and blur strength")
text(40,706,"MPI communication at full strength",14,True,teal)
rows=[["Ranks","512 comm. ms","Share","1024 comm. ms","Share"]]
for n in (1,2,4,8):
    row=[n]
    for w in (512,1024):
        r=data["1.00",w,"MPI",n]
        row.extend([f"{float(r['Communication_total_ms']):.3f}",f"{float(r['Communication_percent']):.1f}%"])
    rows.append(row)
y=table(678,[48,122,243,320,472],rows)
y=para(y,"Each rank sums broadcast, scatter, halo exchange and gather. The maximum sum across ranks is recorded per run. Its median divided by median elapsed time estimates the share spent in MPI calls, including waiting. Stage maxima can come from different ranks, so adding stage medians would overstate some totals.")
y=para(y,"For 1024 x 1024, the median maximum gather time rose from 0.64 ms at four ranks to 5.46 ms at eight. The halo exchange took only 0.39 ms at eight. Gathering and waiting deserve investigation before optimizing halo traffic.")
text(40,y-3,"Strength sweep   /   3 x 3 kernel, median milliseconds",14,True,teal)
rows=[["Strength","Size","Sequential","OpenMP (4)","MPI (4)"]]
for w in (512,1024):
    for a in ("0.25","0.50","0.75","1.00"):
        rows.append([a,f"{w} x {w}"]+[f"{val(w,m,n,a):.3f}" for m,n in (("Sequential",1),("OpenMP",4),("MPI",4))])
y=table(y-31,[48,126,237,354,470],rows)
y=para(y,"Changing strength leaves the loop bounds and blend operations unchanged. The timings vary across runs without establishing a consistent cost trend. This sweep does not isolate the overhead of blending versus a filter with no blend operation.")
y=section(y,"Conclusion and improvements","Start with four MPI ranks for these inputs on this host. Recheck on the target Mac. Try reusing buffers, pinning workers and overlapping communication with interior rows. A separable box filter could reduce work from K squared to about 2K samples per channel if rounding occurs only at the end.")
text(40,58,"Data: results/benchmarks/"+base.name+"   /   square images, sizes in pixels",9,True,teal)
c.save()

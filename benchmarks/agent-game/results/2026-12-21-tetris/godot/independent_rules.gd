extends SceneTree
const RULES=preload("res://scripts/rules.gd")
var checks=[]
func check(label,ok):
 checks.append({"name":label,"passed":bool(ok)})
 print("EXTERNAL %s | %s" % ["PASS" if ok else "FAIL",label])
func _initialize():
 var ok=true
 for seed_value in range(1,33):
  var r=RULES.new(seed_value)
  var stream=[r.kind]
  for n in range(699):
   r.refill();stream.append(r.queue.pop_front())
  for n in range(100):
   var counts={}
   for i in range(7):counts[stream[n*7+i]]=counts.get(stream[n*7+i],0)+1
   if counts.size()!=7:ok=false
 check("seven-bag permutations across 32 seeds and 3200 bags",ok)
 ok=true
 for k in RULES.KINDS:
  var r=RULES.new(1);r.kind=k;r.rotation=0;r.x=3;r.y=8
  var before=r.cells()
  for n in range(4):ok=r.rotate(1) and ok
  ok=ok and r.x==3 and r.y==8 and r.rotation==0 and r.cells()==before
 check("all shapes four CW rotations restore occupied cells",ok)
 ok=true
 for k in RULES.KINDS:
  var r=RULES.new(1);r.kind=k;r.rotation=0;r.x=3;r.y=2
  var landing=r.ghost_y();var cells=r.cells(k,0,3,landing);var distance=r.hard_drop()
  ok=ok and distance==landing-2 and r.score==2*distance and not r.hold_used
  for c in cells:ok=ok and r.board[c.y][c.x]==k
 check("ghost harddrop exact distance and score for every kind",ok)
 var r=RULES.new(31);var first=r.kind
 ok=r.use_hold();ok=ok and r.hold==first and not r.use_hold();r.hard_drop();ok=ok and not r.hold_used and r.use_hold();ok=ok and r.kind==first and r.hold!=first and r.rotation==0 and r.x==3
 check("hold empty and swap once then unlock after lock",ok)
 for n in range(1,5):
  r=RULES.new(1);r.kind="I";r.rotation=1;r.x=2;r.y=16
  for y in range(20-n,20):
   for x in range(10):
    if x!=4:r.board[y][x]="Z"
  r.lock_piece();ok=r.lines==n and r.score==[0,100,300,500,800][n]
  var occupied=0
  for row in r.board:
   for v in row:
    if v!="":occupied+=1
  check("%d rows clear atomically with exact score"%n,ok and occupied==4-n)
 r=RULES.new(1);r.board[16][0]="O";r.board[18][1]="T"
 for x in range(10):r.board[17][x]="Z";r.board[19][x]="Z"
 var rows=r.clear_rows()
 check("nonadjacent full rows preserve intervening row ordering",rows.size()==2 and r.board[18][0]=="O" and r.board[19][1]=="T")
 r=RULES.new(1);ok=r.award_clear(4)==800;r.award_clear(0);ok=ok and r.combo==-1 and r.back_to_back;ok=ok and r.award_clear(4)==1200 and r.award_clear(1)==150 and not r.back_to_back and r.score==2150
 check("combo and B2B exact scores and nonclear persistence",ok)
 r=RULES.new(1);r.lines=9;r.award_clear(1);ok=r.lines==10 and r.level==2 and r.score==100;var y=r.y;ok=ok and r.soft_drop() and r.score==101 and r.y==y+1
 check("level threshold and softdrop point",ok)
 r=RULES.new(1);r.toggle_pause();var k=r.kind;var x=r.x;y=r.y;ok=not r.move(1) and not r.rotate(1) and not r.use_hold() and r.hard_drop()==0;r.tick(10);ok=ok and r.kind==k and r.x==x and r.y==y and r.score==0 and r.elapsed==0
 check("pause freezes rule state and all commands",ok)
 r=RULES.new(1);r.kind="O";r.rotation=0;r.x=3;r.y=18;r.events.clear();r.tick(.49);ok=not r.events.any(func(e):return e.type=="lock")
 for n in range(30):ok=r.move(1 if n%2==0 else -1) and ok
 ok=ok and r.lock_resets==15;r.tick(.51);ok=ok and r.events.any(func(e):return e.type=="lock")
 check("lock delay reset cap and lock after expiry",ok)
 r=RULES.new(1)
 for xx in range(10):r.board[0][xx]="Z"
 r.spawn("T");ok=r.game_over;r.score=999;r.lines=20;r.level=3;r.combo=2;r.back_to_back=true;r.hold="S";r.hold_used=true;r.paused=true;r.restart(1)
 ok=ok and not r.game_over and not r.paused and not r.hold_used and r.hold=="" and r.score==0 and r.lines==0 and r.level==1 and r.combo==-1 and not r.back_to_back and r.elapsed==0 and r.gravity_timer==0 and r.lock_timer==0 and r.lock_resets==0
 for row in r.board:
  for v in row:ok=ok and v==""
 check("blocked spawn topout plus complete restart",ok)
 var failed=checks.filter(func(c):return not c.passed)
 var f=FileAccess.open("res://independent-rules.json",FileAccess.WRITE);f.store_string(JSON.stringify({"checks":checks,"failures":failed},"  "));f.close()
 print("EXTERNAL RESULT | %d passed | %d failed"%[checks.size()-failed.size(),failed.size()]);quit(0 if failed.is_empty() else 1)

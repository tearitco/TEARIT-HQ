var p=location.pathname;
function say(t){console.log('R '+t);}
if(p==='/set'){
  localStorage.setItem('a','1');
  localStorage.setItem('big',new Array(10001).join('x'));
  for(var i=0;i<300;i++)localStorage.setItem('k'+i,'v'+i);
  try{localStorage.setItem('huge',new Array(6000001).join('y'));say('quota=none');}catch(e){say('quota='+e.name);}
  sessionStorage.setItem('s',new Array(10001).join('z'));
  say('session='+sessionStorage.getItem('s').length);
}
say(p+' len='+localStorage.length+' big='+((localStorage.getItem('big')||'').length)+' a='+localStorage.getItem('a')+' k299='+localStorage.getItem('k299'));

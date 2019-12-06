var nav_timeout;
var snackbar_txt;

// === On Content Loaded ===
document.addEventListener("DOMContentLoaded", function(event){
	snackbar_txt = document.getElementById("snackbar").innerHTML;
	console.log(snackbar_txt)
});

// ========= NAV BARS =========
var navBars = {
	"navbar"      : {'btn-home':'panel-home' , 'btn-tda':'panel-tda' , 'btn-tloss':'panel-tloss' , 'btn-btr':'panel-btr'},
	"panel-btr"   : {'btn-btr1':'btr1' , 'btn-btr2':'btr2' , 'btn-btr3':'btr3'},
	"panel-tloss" : {'btn-tloss1':'tloss1' , 'btn-tloss2':'tloss2' , 'btn-tloss3':'tloss3'}
}

function nav() {
	var navID  = event.srcElement.parentNode.parentNode.parentNode.id;
	var navBar = navBars[navID];

	try { document.querySelector('#' + navID + ' .active').classList.remove('active'); }
	catch (err) {/*do nothing -- .active not set yet*/}

	document.querySelector('#'+navID+' #'.concat(event.srcElement.id)).classList.add('active');

	document.getElementById("snackbar").classList.remove("show");
	clearTimeout(nav_timeout);
	for (var btn in navBar) {
		var panel = navBar[btn];
		document.getElementById(panel).style.display = "none";
		if (event.srcElement.id === btn)  {document.getElementById(panel).style.display = "block";}
	}
	announce('Now showing :  '.concat(event.srcElement.id.substr(4)));
}


// === Main Nav Bar ===
// function nav() {
// 	console.log(event.srcElement.parentNode.parentNode.parentNode.id);

// 	try { document.querySelector('#navbar .active').classList.remove('active'); }
// 	catch (err) {/*do nothing -- .active not set yet*/}
	
// 	document.querySelector('#navbar #'.concat(event.srcElement.id)).classList.add('active');

// 	document.getElementById("snackbar").classList.remove("show");
// 	clearTimeout(nav_timeout);

// 	document.getElementById('panel-home').style.display = "none";
// 	document.getElementById('panel-tda').style.display = "none";
// 	document.getElementById('panel-tloss').style.display = "none";
// 	document.getElementById('panel-btr').style.display = "none";

// 	if (event.srcElement.id === 'btn-home')  {document.getElementById('panel-home').style.display = "block";}
// 	if (event.srcElement.id === 'btn-tda')   {document.getElementById('panel-tda').style.display = "block";}
// 	if (event.srcElement.id === 'btn-tloss') {document.getElementById('panel-tloss').style.display = "block";}
// 	if (event.srcElement.id === 'btn-btr')   {document.getElementById('panel-btr').style.display = "block";}

// 	announce('Now showing :  '.concat(event.srcElement.id.substr(4)));
// }


// === BTR/small_uVis Nav Bar ===
// function btr_nav() {
// 	console.log(event.srcElement.parentNode.parentNode.parentNode.id);

// 	try { document.querySelector('#panel-btr .active').classList.remove('active'); }
// 	catch (err) {/*do nothing -- .active not set yet*/}
	
// 	document.querySelector('#panel-btr #'.concat(event.srcElement.id)).classList.add('active');

// 	document.getElementById("snackbar").classList.remove("show");
// 	clearTimeout(nav_timeout);

// 	document.getElementById('btr1').style.display = "none";
// 	document.getElementById('btr2').style.display = "none";

// 	if (event.srcElement.id === 'btn-btr1') {document.getElementById('btr1').style.display = "block";}
// 	if (event.srcElement.id === 'btn-btr2') {document.getElementById('btr2').style.display = "block";}

// 	announce('Now showing :  '.concat(event.srcElement.id.substr(4)));
// }


// === TLoss Nav Bar ===
// function tloss_nav() {
// 	console.log(event.srcElement.parentNode.parentNode.parentNode.id);

// 	try { document.querySelector('#panel-tloss .active').classList.remove('active'); }
// 	catch (err) {/*do nothing -- .active not set yet*/}
	
// 	document.querySelector('#panel-tloss #'.concat(event.srcElement.id)).classList.add('active');

// 	document.getElementById("snackbar").classList.remove("show");
// 	clearTimeout(nav_timeout);

// 	document.getElementById('tloss1').style.display = "none";
// 	document.getElementById('tloss2').style.display = "none";
// 	document.getElementById('tloss3').style.display = "none";

// 	if (event.srcElement.id === 'btn-tloss1') {document.getElementById('tloss1').style.display = "block";}
// 	if (event.srcElement.id === 'btn-tloss2') {document.getElementById('tloss2').style.display = "block";}
// 	if (event.srcElement.id === 'btn-tloss3') {document.getElementById('tloss3').style.display = "block";}

// 	announce('Now showing :  '.concat(event.srcElement.id.substr(4)));
// }


// ========= UTILS =========

function announce(msg) {
	var x = document.getElementById("snackbar");

	if (typeof msg !== 'undefined') {x.innerHTML = msg;}
	x.className = "show";
	nav_timeout = setTimeout(
		function(){
			x.classList = x.className.replace("show", "");
			x.innerHTML = snackbar_txt;
		}, 3000);

}
var nav_timeout;
var snackbar_txt;

// === On Content Loaded ===
document.addEventListener("DOMContentLoaded", function(event){
	snackbar_txt = document.getElementById("snackbar").innerHTML;
	console.log(snackbar_txt)
});


// ========= NAV BARS =========
var navBars = {
	"navbar"      : {'btn-home':'panel-home' , 'btn-tda':'panel-tda' , 'btn-tloss':'panel-tloss' , 'btn-btr':'panel-btr' , 'btn-trkr':'panel-trkr'},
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
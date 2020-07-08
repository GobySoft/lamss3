'use strict';

var nav_timeout;
var snackbar_txt;
var can_bokeh = false;

// console.log(window.location.href)
// console.log(window.location.hostname)
// console.log('Using protocol: '+window.location.protocol)

// === On Content Loaded ===
document.addEventListener('DOMContentLoaded', function(event){
  snackbar_txt = document.getElementById('snackbar').getElementsByTagName('p')[0].innerHTML;
  // console.log(snackbar_txt)
  can_bokeh = true;

  $('#clock').parent().css('cursor','auto');
  $('#loader1').parent().css('cursor','auto');

  // === SUB-MENU :: Set first child active ===
  // activate first child in local nav bars
  $('.tab-container li:first-child').addClass('selected');
  // activate first child level-2 plot_panel (id ends with *1) **regardless** of whether parent has local navbar
  $('.plot_panel.plot_panel [id$=1]').css('display','block');

  // activate first panel in each of the navbars
  var panel;
  for (var navBar in navBars) {
    if (navBar.substr(0,4)==='nav-') {
      panel = Object.entries(navBars[navBar])[0][1];
      try {document.getElementById(panel).style.display = 'block';}
      catch (err) {console.log('Error occurred : could not set style.display for '+panel)}
    }
  }

});


// ========= NAV BARS =========
var navBars = {
  'navbar'   : {'btn-home':'panel-home','btn-top':'panel-topside','btn-auv':'panel-auv','btn-mdls':'panel-models'},

  'nav-top'  : {'btn-top-tloss':'panel-top-tloss','btn-top-btr' :'panel-top-btr' ,'btn-top-trkr' :'panel-top-trkr',
                'btn-top-eeof' :'panel-top-eeof' ,'btn-top-ire' :'panel-top-ire'},
                // 'btn-top-ire'  :'panel-top-ire'  ,'btn-top-tda' :'panel-top-tda'},

  'nav-auv'  : {'btn-auv-uvis':'panel-auv-uvis'  ,'btn-auv-eeof':'panel-auv-eeof','btn-auv-ire' :'panel-auv-ire'},

  'nav-mdls' : {'btn-mdls-tda':'panel-mdls-tda','btn-mdls-env':'panel-mdls-env'},


  // 'nav-top-tloss' : {'btn-top-tloss1':'tloss1' , 'btn-top-tloss2':'tloss2' , 'btn-top-tloss3':'tloss3'},
  // 'nav-top-tloss' : {'btn-top-tloss1':'tloss1'},
  // 'nav-top-btr'   : {'btn-top-btr1'  :'btr1'},
  // 'nav-top-trkr'  : {'btn-top-trkr1' :'trkr1'},
  // 'nav-top-eeof'  : {'btn-top-eeof1' :'top-eeof1'},
  // 'nav-top-ire'   : {'btn-top-ire1'  :'top-ire1'},

  'nav-auv-uvis' : {'btn-auv-uvis1':'uvis1' , 'btn-auv-uvis2':'uvis2'},
  // 'nav-auv-eeof' : {'btn-auv-eeof1':'auv-eeof1'},
  // 'nav-auv-ire'  : {'btn-auv-ire1' :'auv-ire1'},

  // 'nav-mdls-tda' : {'btn-mdls-tda1':'mdls-tda1'},
  // 'nav-mdls-env' : {'btn-mdls-env1':'mdls-env1'},
}

function nav(event,navID,btnID) {

  event = event.originalEvent;
  var navBar = navBars[navID];

  try { document.querySelector('#header-menu .active').classList.remove('active'); }
  catch (err) {/*do nothing -- .active not set yet*/}

  try { document.querySelector('#' + navID + ' .active').classList.remove('active'); }
  catch (err) {/*do nothing -- .active not set yet*/}

  document.getElementById('snackbar').classList.remove('show');
  clearTimeout(nav_timeout);

  for (var btn in navBar) {
    var panel = navBar[btn];
    // console.log(panel)
    document.getElementById(panel).style.display = 'none';
    if (btnID === 'btn-home') {document.getElementById(panel).style.display ='';}
    else if (btnID === btn)  {document.getElementById(panel).style.display = 'block';}
  }
  announce('Now showing :  '.concat(navBar[btnID].substr(6)));

  resize();
}

function call_liaison(event) {
  event.originalEvent.target.port=50001;
}


// ========= UTILS =========

function announce(msg) {
  var x = document.getElementById('snackbar');
  var xp = x.getElementsByTagName('p')[0]

  if (typeof msg !== 'undefined') {xp.innerHTML = msg;}
  x.className = 'show';
  nav_timeout = setTimeout(
    function(){
      x.classList = x.className.replace('show', '');
      xp.innerHTML = snackbar_txt;
    }, 3000);
}

function resize() {
    var body_height = document.body.clientHeight,
        cont_height = document.getElementById('container').clientHeight,
        foot_height = document.getElementsByTagName('footer')[0].clientHeight;

    document.getElementById('debug-in').style.height = '0px';
    if (cont_height + foot_height < body_height) {
      document.getElementById('debug-in').style.height = (body_height - cont_height - foot_height) + 'px';
    }
}

window.onresize = resize;


// ============



// TOGGLE DROPDOWN MENU
// Show / Hide menu when clicked
$('.has-sub .nav-dropdown-link').on('click', function(e) { // Find all with ID
  $('.dropdown-menu').not($(this).parent().children('.dropdown-menu')).removeClass('dropdown-shown'); // Hide other menus
  $('.has-sub').not($(this).parent()).removeClass('active');
  $(this).parent().children('.dropdown-menu').toggleClass('dropdown-shown');
  $(this).parent().toggleClass('active');
});

$('section').not('#header-btn').on('click', function(e) { // Hide when clicking section (will modify later)
    $('.dropdown-menu').removeClass('dropdown-shown'); // Hide other menus clicking on window
    $('#header-menu').removeClass('active');
    $('.nav-item').removeClass('active');
});


// TOGGLE HEADER-NAV
// Show dropdown when clicked
$('#header-btn').on('click', function(e) {
  $('#header-menu').toggleClass('active');
  $('.nav-btn').toggleClass('active');
});

// Hide menu after clicking menu item
$('.dropdown-menu li').on('click', function(e) {
  nav(e,'navbar',$(this).find('[id^=btn-]').attr('id'));
  $('#header-menu').removeClass('active');
  $('.nav-btn').removeClass('active');
  // $('.has-sub').removeClass('active');
  // $('.dropdown-menu').removeClass('dropdown-shown'); // Hide other menus clicking on window
});


// $('#btn-home').on('click', function(e) {
//   nav(e,'navbar','btn-home');
//   $('#header-menu').removeClass('active');
//   $('.nav-btn').removeClass('active');
//   $('#btn-home').parent().addClass('active');
// });


$('#btn-goby').on('click', function (e) {
  $(this).attr('href', '#');
  window.open(window.location.protocol+'//'+window.location.hostname+':50001','_blank')
});

$('#btn-goby').on('mouseover', function (e) {
  $(this).attr('href', window.location.protocol+'//'+window.location.hostname+':50001');
});

$('.tab-container li').on('click',function(e) {
  nav(e,$(this).closest('[id^=nav]').attr('id'),$(this).attr('id'));
  $(this).parent().children('li').removeClass('selected');
  $(this).addClass('selected');
});


// console.log($('.tab-container').parent().children('plot_panel')[0])
// $('.plot_panel .plot_panel:first-child').


//
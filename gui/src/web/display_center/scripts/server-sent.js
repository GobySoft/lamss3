'use strict';

// var last_embed = new Date().getTime();

var connect_timeout;
var reconnect_counter = 0;
var plot_height_reset;

var new_plots = {};
var lamssDC = lamssDC || {};


// BokehJS 3 takes images as 2D ndarrays, not nested arrays
function lamssDC_images(images) {
	var nd = Bokeh.require("core/util/ndarray");
	return images.map(function(im) {
		if (!Array.isArray(im)) {return im;}
		return nd.ndarray(im.flat(), {dtype: "float64", shape: [im.length, im[0].length]});
	});
}

function _onmessage (event) {
	// console.log("message received!");
	if (event.data.substr(0,6) === "bokeh:") {
		console.log("RECEIVED: " +event.data.substr(0,50)+'[...]');
	} else if (event.data.substr(0,10) === "plot_data:") {
		console.log("RECEIVED: " +event.data.substr(0,50)+'[...]');
	} else {
		console.log("RECEIVED: " +event.data);
	}

	if (event.data.substr(0,6) === "bokeh:") {
		// === HANDLE PAYLOAD: Bokeh ===
		var json_in = JSON.parse(event.data.substr(6));
		if (can_bokeh && document.visibilityState=='visible') {
			// Temporarily lock element height
			var plot_height = document.getElementById(json_in['target_id']).clientHeight;
			document.getElementById(json_in['target_id']).style.height = plot_height+'px';
			document.getElementById(json_in['target_id']).innerHTML = '';
			Bokeh.embed.embed_item(json_in);

			plot_height_reset = setTimeout( function(){
					document.getElementById(json_in['target_id']).style.height = '';
					resize(); // resize() defined in nav.js
			  }, 100);

			// console.log(document.visibilityState);
		} else {
			new_plots[json_in['target_id']] = json_in;
			console.log(new_plots);
		}

	} else if (event.data.substr(0,10) === "plot_data:") {
		var json_in = JSON.parse(event.data.substr(10).replaceAll("NaN", "null"));

		for (var key in json_in['data']){
			for (var it in json_in['data'][key]){
				json_in['data'][key][it] = json_in['data'][key][it].map((n)=>{
					if(!Array.isArray(n)) {
						return (n==null) ? NaN : n
					} else if (!Array.isArray(n[0])) {
						return n.map((nn) => (nn==null) ? NaN : nn)
					} else if (!Array.isArray(n[0][0])) {
						return n.map((nn) => {return nn.map((nnn) => (nnn==null) ? NaN : nnn)})
					} else {
						return n;
					}

				})
			}

		}

		for (var key in json_in['data']){
			if (json_in['data'][key].hasOwnProperty('image')) {
				json_in['data'][key]['image'] = lamssDC_images(json_in['data'][key]['image']);
			}
		}

		// console.log(json_in['target_id']);
		// console.log(json_in['data']);

		for (var it in lamssDC){
			if (lamssDC[it].target_id == json_in['target_id']){
				lamssDC[it].handle_sources(json_in['data']);
				lamssDC[it].handle_opts(json_in['opts']);
			}
		}
	} else if (event.data.substr(0,4) === "img:") {
		// === HANDLE PAYLOAD: Image ===
		var img_stats = JSON.parse(event.data.substr(4));
		var image = document.querySelector('#' + img_stats.id + ' img');
		image.src = img_stats.src + "?" + img_stats.time;

	} else if (event.data.substr(0,5) === "json:") {
		// === HANDLE PAYLOAD: JSON (non-Bokeh) ===
		try { var json_in = JSON.parse(event.data.substr(5)); }
		catch (err) {console.log("error parsing JSON");}

		if (json_in.hasOwnProperty('eofs')) {
			var vals = json_in['eofs'];

			// Reset EOF Table
			for (ii = 1; ii < 9; ii++) {
				eof = "eof"+ii;
				document.getElementById(eof).innerHTML = "--";
				document.getElementById(eof).className = document.getElementById(eof).className.replace("active","");
			}

			for (var eof in vals) {
				console.log(vals[eof]);
				document.getElementById(eof).innerHTML = vals[eof];
				document.getElementById(eof).className = "active";
			}
		}

		// console.log(json_in);

	} else if (event.data.substr(0,4) === "dbm:") {
		document.getElementById("debug-in").innerHTML += "Debug Msg:   " + event.data.substr(4) + "<br>";
	} else if (event.data.substr(0,4) === "msg:") {
		document.getElementById("debug-in").innerHTML += "Msg:   " + event.data.substr(4) + "<br>";
	} else if (event.data.substr(0,4) === "log:") {
		console.log(event.data.substr(4));
	} else {
		console.log("unknown event!");
		document.getElementById("debug-in").innerHTML += "unknown : "+ event.data + "<br>";
	}
};

function _onopen () {
	// console.log("onopen called");
	document.getElementById("loader1").style.display = "none";
	document.getElementById("loader2").style.display = "none";
	reconnect_counter = 0;
	clearTimeout(connect_timeout);
	ws.send('web_client');
};

// if(typeof(EventSource) !== "undefined") {
// 	console.log(typeof(EventSource))
// 	var source = new EventSource("scripts/lamss_display_updater.php");
// 	source.onmessage = _onmessage;
// 	source.onconnect = _onconnect;
// } else {
// 	document.getElementById("result").innerHTML = "Sorry, your browser does not support server-sent events...";
// }

function _onclose () {
	console.log('WebSocket closed!');
	document.getElementById("loader1").style.display = "flex";
	document.getElementById("loader2").style.display = "flex";
	connect_timeout = setTimeout( function(){
		connect();
  }, 3000);
}

function _onerror () {
	// onerror is followed by onclose; use onclose to reconnect
	console.log('Could not connect to WebSocket server. Will try again in 3 seconds. Attempt number: '+reconnect_counter);
	reconnect_counter += 1;
}

function connect () {
	if (window.location.protocol=='https:') {
		ws = new WebSocket("wss://"+window.location.hostname+":"+lamssDC_config.ws_port+"/");
	} else {
		ws = new WebSocket("ws://"+window.location.hostname+":"+lamssDC_config.ws_port+"/");
	};
	ws.onmessage = _onmessage;
	ws.onopen    = _onopen;
	ws.onclose   = _onclose;
	ws.onerror   = _onerror;
}


if(typeof(EventSource) !== "undefined") {
	var ws;
	connect();
} else {
	document.getElementById("result").innerHTML = "Sorry, your browser does not support WebSockets...";
};



document.onvisibilitychange = function(){
	if (can_bokeh && document.visibilityState=='visible') {
		for (var target_id in new_plots) {
			console.log('Embedding archived : '+target_id);

			var plot_height = document.getElementById(target_id).clientHeight;
			document.getElementById(target_id).style.height = plot_height+'px';
			document.getElementById(target_id).innerHTML = '';

			Bokeh.embed.embed_item(new_plots[target_id]);

			plot_height_reset = setTimeout( function(){
					document.getElementById(target_id).style.height = '';
					resize(); // resize() defined in nav.js
			  }, 100);

			delete new_plots[target_id];
		}
	}
	console.log('Remaining buffered plots:');
	console.log(new_plots);
};

for (var select_id of ['tloss-select-1', 'tloss-select-2']) {
	for (var platform of lamssDC_config.platforms || []) {
		$('#'+select_id).append($('<option>').text(platform));
	}
}

$('#tloss-send').on('click', function (e) {

	var tls = document.getElementById("tloss-select-1");
	var tls_str = tls.options[tls.selectedIndex].text;
	var tlr = document.getElementById("tloss-select-2");
	var tlr_str = tlr.options[tlr.selectedIndex].text;

	console.log(tls_str);
	console.log(tlr_str);

	if (tls_str==tlr_str) {
		console.log("Cannot send same source and receiver for TLOSS");
		announce("Please select distinct Source and Target values!");
	} else {
		if (ws.readyState===WebSocket.OPEN) {
			var out_msg = new Object();
			out_msg.name = "tloss-send";
			out_msg.veh1 = tlr_str;
			out_msg.veh2 = tls_str;
			ws.send(JSON.stringify(out_msg));
		} else {
			console.log("Cannot send - not connected")
		}
	}


});

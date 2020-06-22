// var last_embed = new Date().getTime();
var connect_timeout;
var reconnect_counter = 0;

function _onmessage (event) {
	// console.log("message received!");
	if (event.data.substr(0,6) === "bokeh:") {
		console.log("RECEIVED: " +event.data.substr(0,50)+'[...]');
	} else {
		console.log("RECEIVED: " +event.data);
	}

	if (event.data.substr(0,6) === "bokeh:") {

		// var t_embed = new Date().getTime();

		// if (t_embed > (last_embed+1000)) {
			var json_in = JSON.parse(event.data.substr(6));
			document.getElementById(json_in['target_id']).innerHTML = '';
			if (can_bokeh) {
				Bokeh.embed.embed_item(json_in);
			}
			last_embed = new Date().getTime()+100;
		// }

	} else if (event.data.substr(0,4) === "img:") {
		var img_stats = JSON.parse(event.data.substr(4));
		var image = document.querySelector('#' + img_stats.id + ' img');
		image.src = img_stats.src + "?" + img_stats.time;

	} else if (event.data.substr(0,5) === "json:") {
		try { var json_in = JSON.parse(event.data.substr(5)); }
		catch (err) {console.log("error parsing JSON");}

		if (json_in.hasOwnProperty('eofs')) {
			var vals = json_in['eofs'];

			// Disable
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
	document.getElementById("loader").style.display = "none";
	reconnect_counter = 0;
	clearTimeout(connect_timeout);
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
	document.getElementById("loader").style.display = "flex";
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
		ws = new WebSocket("wss://"+window.location.hostname+":6789/");
	} else {
		ws = new WebSocket("ws://"+window.location.hostname+":6789/");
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

// true && console.log('test');
// false && console.log('test2');



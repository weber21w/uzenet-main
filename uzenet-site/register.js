const byId = id => document.getElementById(id);
let turnstileWidget = null;
let turnstileToken = "";
let agreementVersion = "";
const emailToken = new URLSearchParams(location.hash.slice(1)).get("verify") || "";
if(location.hash) history.replaceState(null, "", location.pathname);
const hasEmailToken = /^[A-Za-z0-9_-]{43}$/.test(emailToken);
const aliasTouched = {displayName10:false, displayName7:false, displayName4:false};

function suggestAliases(){
	const full = byId("displayName").value.trim();
	for(const [id,width] of [["displayName10",10],["displayName7",7],["displayName4",4]]){
		if(!aliasTouched[id]) byId(id).value = full.slice(0,width);
	}
}

byId("displayName").addEventListener("input", suggestAliases);
for(const id of Object.keys(aliasTouched)){
	byId(id).addEventListener("input", () => { aliasTouched[id] = true; });
}

function message(text, kind=""){
	const element = byId("registerMsg");
	element.textContent = text;
	element.className = `notice ${kind}`;
}

function turnstileApiReady(){
	return window.turnstile && typeof window.turnstile.render === "function";
}

async function initializeCaptcha(){
	try{
		const response = await fetch("/api/config", {credentials:"include"});
		const config = await response.json();
		const agreementResponse = await fetch("/api/service-agreement", {credentials:"include", cache:"no-store"});
		const agreement = await agreementResponse.json();
		if(!agreementResponse.ok || !agreement.version || !Array.isArray(agreement.paragraphs) || !agreement.paragraphs.length) throw new Error("The service agreement could not be loaded. Reload before signing up.");
		agreementVersion = agreement.version;
		byId("agreementText").replaceChildren(...agreement.paragraphs.map(text => { const p=document.createElement("p"); p.textContent=text; return p; }));
		byId("agreementLink").href = agreement.url;
		if(!response.ok) throw new Error("Account service is unavailable.");
		if(config.registration_mode === "invite"){
			byId("registrationTitle").textContent = "Invitation required";
			byId("registrationIntro").textContent =
				"Request a UzeNet invitation on the Uzebox forum, then enter the PM code in UNTool (Uzenet Tool). Your account and console certificate are created automatically.";
			byId("registerForm").classList.add("hidden");
			byId("registrationPrompt").classList.add("hidden");
			message("Console enrollment is handled by UNTool (Uzenet Tool).");
			return;
		}
		if(!config.registration_available || !config.turnstile_sitekey){
			throw new Error("Online registration is not configured yet.");
		}
		const needsEmail = config.email_verification_required && !hasEmailToken;
		byId(needsEmail ? "emailForm" : "registerForm").classList.remove("hidden");
		byId("registrationTitle").textContent = needsEmail ? "Verify your email" : "Create your account";
		byId("registrationIntro").textContent = needsEmail
			? "Start with your email address. Your signup link expires in 30 minutes."
			: "Choose your player name and password to finish signing up.";
		if(!needsEmail && config.email_verification_required){
			const restart = document.createElement("a");
			restart.href = "/register.html";
			restart.textContent = "Request a new signup link";
			byId("registrationPrompt").appendChild(restart);
		}
		const deadline = Date.now() + 10000;
		while(!turnstileApiReady() && Date.now() < deadline){
			await new Promise(resolve => setTimeout(resolve, 50));
		}
		if(!turnstileApiReady()) throw new Error("Human verification could not be loaded.");
		const container = byId("turnstileContainer");
		if(!container) throw new Error("Human verification container is missing.");
		turnstileWidget = window.turnstile.render(container, {
			sitekey: config.turnstile_sitekey,
			action: "register",
			theme: "dark",
			callback: token => {
				turnstileToken = token;
				message("");
				byId("emailButton").disabled = false;
				byId("registerButton").disabled = false;
			},
			"expired-callback": () => {
                turnstileToken = "";
                byId("emailButton").disabled = byId("registerButton").disabled = true;
            },
            "error-callback": code => {
                turnstileToken = "";
                byId("emailButton").disabled = byId("registerButton").disabled = true;
                message(String(code) === "110200"
                    ? "Human verification is unavailable: this hostname is not authorized in the site's Cloudflare Turnstile settings."
                    : "Human verification failed. Please reload and try again. Error: " + code, "error");
                return true;
            }
		});
	}catch(error){
		message(error.message, "error");
		byId("emailButton").disabled = byId("registerButton").disabled = true;
	}
}

byId("registerForm").addEventListener("submit", async event => {
	event.preventDefault();
	if(!agreementVersion || !byId("acceptTerms").checked){
		message("Read and agree to the service agreement and activity logging notice first.", "error");
		return;
	}
	const password = byId("password").value;
	if(password !== byId("confirmPassword").value){
		message("The passwords do not match.", "error");
		return;
	}
	if(!turnstileToken){
		message("Complete the human verification first.", "error");
		return;
	}
	const button = byId("registerButton");
	button.disabled = true;
	message("Creating your account…");
	try{
		const response = await fetch("/api/register", {
			method:"POST",
			headers:{"content-type":"application/json"},
			credentials:"include",
			body: JSON.stringify({
				display_name: byId("displayName").value.trim(),
				display_name_10: byId("displayName10").value.trim(),
				display_name_7: byId("displayName7").value.trim(),
				display_name_4: byId("displayName4").value.trim(),
				password,
				email_token: emailToken,
				terms_accepted: byId("acceptTerms").checked,
				terms_version: agreementVersion,
				turnstile_token: turnstileToken
			})
		});
		const result = await response.json().catch(() => ({}));
		if(!response.ok) throw new Error(result.error || `Registration failed (${response.status}).`);
		byId("registerForm").classList.add("hidden");
		byId("turnstileContainer").classList.add("hidden");
		byId("registrationPrompt").classList.add("hidden");
		byId("registrationTitle").textContent = "Account created";
		byId("registrationIntro").textContent =
			"You are signed in. Save your recovery code before continuing to your Account page.";
		byId("recoveryCode").textContent = result.recovery_code;
		byId("recoveryCodeBox").classList.remove("hidden");
		message("Your UzeNet account is ready.", "success");
        // Hand off the one-time code within this tab; the account page consumes it.
        try{
            sessionStorage.setItem("uzenet.signupRecoveryCode", result.recovery_code);
            location.replace("/account.html");
        }catch{
            // Storage can be disabled. Keep the code visible rather than losing it.
            byId("continueToAccount").focus();
            byId("recoveryCodeBox").scrollIntoView({block:"center"});
        }
	}catch(error){
		message(error.message, "error");
		button.disabled = false;
		turnstileToken = "";
		if(window.turnstile && typeof window.turnstile.reset === "function"
			&& turnstileWidget !== null) window.turnstile.reset(turnstileWidget);
	}
});

byId("emailForm").addEventListener("submit", async event => {
	event.preventDefault();
	if(!turnstileToken){ message("Complete the human verification first.", "error"); return; }
	byId("emailButton").disabled = true;
	message("Sending your signup link…");
	try{
		const response = await fetch("/api/signup-email", {
			method: "POST", headers: {"content-type": "application/json"},
			body: JSON.stringify({email: byId("signupEmail").value.trim(), turnstile_token: turnstileToken})
		});
		const result = await response.json();
		if(!response.ok) throw new Error(result.error || "Email could not be sent. Try again later.");
		message(result.message, "success");
		byId("emailButton").textContent = "Resend signup link";
	}catch(error){ message(error.message, "error"); }
	finally{
		turnstileToken = "";
		if(window.turnstile && turnstileWidget !== null) window.turnstile.reset(turnstileWidget);
	}
});

initializeCaptcha();
